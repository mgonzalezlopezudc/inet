//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/DenmService.h"

#include <cmath>
#include <vector>

#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h"
#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

class EmergencyBrakeApp : public SimpleModule, public cListener
{
  protected:
    struct Observation {
        simtime_t generation = -1;
        Coord position;
        double speed = 0;
        double heading = 0;
        bool valid = false;
    };

    Observation leader, follower;
    std::vector<simtime_t> deadlineIntervals, congestedDeadlineIntervals;
    opp_component_ptr<cModule> cam;
    opp_component_ptr<ItsPosition> position;
    cMessage *timer = nullptr;
    opp_component_ptr<SumoMobility> mobility;
    bool braking = false;
    its::DenmActionId action;
    simtime_t cancelAfter;

    void initialize() override
    {
        SimpleModule::initialize();
        mobility = getModuleFromPar<SumoMobility>(par("mobilityModule"), this);
        const auto radius = par("radius").intValue();
        const auto duration = par("duration").intValue();
        cancelAfter = par("cancelAfter");
        if (par("repetitionInterval").doubleValue() < 0 || par("repetitionDuration").doubleValue() < 0 ||
                par("congestedRepetitionInterval").doubleValue() < 0)
            throw cRuntimeError("Brake warning repetition times must be nonnegative");
        const auto threshold = par("congestionThreshold").doubleValue();
        if (par("maxSubmissions").intValue() < 0)
            throw cRuntimeError("Brake warning submission limit must be nonnegative");
        auto readIntervals = [&](const char *name, std::vector<simtime_t>& intervals) {
            for (const auto& token : cStringTokenizer(par(name)).asVector()) {
                auto interval = SimTime::parse(token.c_str());
                if (interval <= SIMTIME_ZERO)
                    throw cRuntimeError("Brake deadline intervals must be positive");
                intervals.push_back(interval);
            }
        };
        readIntervals("deadlineIntervals", deadlineIntervals);
        readIntervals("congestedDeadlineIntervals", congestedDeadlineIntervals);
        if (par("useLocalBusyRatioForDeadline").boolValue() &&
                (deadlineIntervals.empty() || par("congestionSourceModule").stdstringValue().empty()))
            throw cRuntimeError("Local brake deadline selection requires interval tables and a congestion source");
        if (deadlineIntervals.size() != congestedDeadlineIntervals.size() ||
                (!deadlineIntervals.empty() && (par("riskCamModule").stdstringValue().empty() ||
                !(par("deadlineStep").doubleValue() > 0) || !(par("processingAllowance").doubleValue() >= 0))))
            throw cRuntimeError("Invalid brake deadline configuration");
        if (!(threshold >= 0 && threshold <= 1))
            throw cRuntimeError("Brake warning congestion threshold must be in [0, 1]");
        if (!par("riskCamModule").stdstringValue().empty()) {
            for (auto name : {"leaderId", "followerId"})
                if (par(name).intValue() < 0 || par(name).intValue() > UINT32_MAX)
                    throw cRuntimeError("Invalid brake warning station parameter '%s'", name);
            if (par("leaderId").intValue() == par("followerId").intValue())
                throw cRuntimeError("Brake warning requires two distinct station IDs");
            for (auto name : {"assumedLeaderDeceleration", "assumedFollowerDeceleration", "leaderLength", "maxCamAge"})
                if (!std::isfinite(par(name).doubleValue()) || par(name).doubleValue() <= 0)
                    throw cRuntimeError("Invalid brake warning parameter '%s'", name);
            if (par("maxCamAge").doubleValue() > 1 || !(par("urgentTime").doubleValue() >= 0) ||
                    !(par("relaxedRepetitionInterval").doubleValue() >= 0))
                throw cRuntimeError("Invalid brake warning timing");
            position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
            cam = getModuleFromPar<cModule>(par("riskCamModule"), this);
            cam->subscribe("camReceived", this);
        }
        if (cancelAfter < SIMTIME_ZERO || cancelAfter >= SimTime(duration) ||
                (cancelAfter > SIMTIME_ZERO && cancelAfter < SimTime(1, SIMTIME_MS)))
            throw cRuntimeError("Cancellation must be disabled or at least 1 ms after braking and before expiry");
        if (radius < 1 || radius > 65535 || duration < 1 || duration > 86400)
            throw cRuntimeError("Invalid brake warning radius or duration");
        timer = new cMessage("brake");
        scheduleAt(par("brakeTime"), timer);
    }

    void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        if (braking)
            return;
        const auto packet = check_and_cast<const Packet *>(value);
        const auto report = its::Cam::decode(packet->peekDataAsBytes()->getBytes());
        if (report.stationId != par("leaderId").intValue() && report.stationId != par("followerId").intValue())
            return;
        auto& observation = report.stationId == par("leaderId").intValue() ? leader : follower;
        // CAM generationDeltaTime wraps every 65536 ms. Only recent reports are usable.
        const auto now = position->getTimestamp();
        const auto generation = position->toSimulationTime(now - static_cast<uint16_t>(now - report.generationDeltaTime));
        if (generation <= observation.generation)
            return;
        observation.generation = generation;
        observation.valid = !report.isRoadsideUnit() && report.speed != 16383 && report.heading <= 3600 &&
                report.position.latitude <= 900000000 && report.position.longitude <= 1800000000;
        if (observation.valid) {
            observation.speed = report.speed * 0.01;
            observation.heading = report.heading * 0.1;
            observation.position = position->toScene(GeoCoord(deg(report.position.latitude * 1e-7),
                    deg(report.position.longitude * 1e-7), m(0)));
        }
    }

    simtime_t selectInterval(simtime_t fallback, bool congested, const ItsPositionSample& sender) const
    {
        const simtime_t maxAge = par("maxCamAge");
        const auto forward = mobility->getCurrentAngularPosition().rotate(Coord::X_AXIS);
        auto project = [&](const Observation& observation) {
            const auto offset = observation.position - sender.scenePosition;
            return offset.x * forward.x + offset.y * forward.y + observation.speed * (simTime() - observation.generation).dbl();
        };
        auto usable = [&](const Observation& observation) {
            return observation.valid && simTime() - observation.generation < maxAge &&
                    std::abs(std::remainder(observation.heading - sender.heading, 360.0)) <= 10;
        };
        if (!usable(leader) || !usable(follower) || follower.speed <= 0 ||
                project(leader) >= 0 || project(follower) >= project(leader)) {
            EV_INFO << "Brake risk unavailable interval=" << fallback << "\n";
            return fallback;
        }
        // Project both CAMs to brake onset before subtracting their positions.
        const double gap = project(leader) - project(follower) - par("leaderLength").doubleValue();
        const double available = gap + leader.speed * leader.speed / (2 * par("assumedLeaderDeceleration").doubleValue());
        const double required = follower.speed * follower.speed / (2 * par("assumedFollowerDeceleration").doubleValue());
        const double budget = (available - required) / follower.speed;
        const bool urgent = budget <= par("urgentTime").doubleValue();
        simtime_t interval = fallback;
        if (!deadlineIntervals.empty()) {
            const auto& intervals = congested ? congestedDeadlineIntervals : deadlineIntervals;
            const double remaining = budget - par("processingAllowance").doubleValue();
            const double slot = std::floor(remaining / par("deadlineStep").doubleValue());
            const size_t index = std::min<double>(intervals.size() - 1, std::max(0.0, slot));
            interval = intervals[index];
            EV_INFO << "Brake deadline remaining=" << remaining << " index=" << index << "\n";
        }
        else if (urgent)
            interval = par("repetitionInterval");
        else if (!congested)
            interval = par("relaxedRepetitionInterval");
        EV_INFO << "Brake risk gap=" << gap << " leaderSpeed=" << leader.speed << " followerSpeed=" << follower.speed
                << " leaderAge=" << simTime() - leader.generation << " followerAge=" << simTime() - follower.generation
                << " budget=" << budget << " urgent=" << urgent << " interval=" << interval << "\n";
        return interval;
    }

    void handleMessage(cMessage *message) override
    {
        if (message != timer)
            throw cRuntimeError("Unexpected brake input");
        if (braking) {
            mobility->releaseSpeedLimit(this);
            if (cancelAfter > SIMTIME_ZERO && par("broadcast").boolValue())
                getModuleFromPar<DenmService>(par("denmModule"), this)->cancel(action);
            emit(registerSignal("brakeEngaged"), 0L);
            return;
        }
        mobility->requestSpeedLimit(this, 0);
        braking = true;
        emit(registerSignal("brakeEngaged"), 1L);
        scheduleAfter(cancelAfter > SIMTIME_ZERO ? cancelAfter : SimTime(par("duration")), timer);
        if (!par("broadcast").boolValue())
            return;
        const auto sender = getModuleFromPar<ItsPosition>(par("positionModule"), this)->sample();
        DenmService::Event event;
        event.position = its::ReferencePosition::fromGeographic(sender.geographicPosition);
        event.area.latitude = event.position.latitude;
        event.area.longitude = event.position.longitude;
        event.area.distanceA = par("radius").intValue();
        event.validityDuration = par("duration").intValue();
        // ETSI ITS CDD V2.4.1, DangerousSituationSubCauseCode.
        event.cause = 99;
        event.subCause = 1;
        event.repetitionInterval = par("repetitionInterval");
        bool congested = false;
        if (!par("congestionSourceModule").stdstringValue().empty()) {
            const auto source = getModuleFromPar<ieee80211::ItsG5Dcc>(par("congestionSourceModule"), this);
            const auto ratio = source->getEffectiveChannelBusyRatio();
            // Until the first measurement is available, retain the configured base interval.
            congested = source->isAvailable() && ratio >= par("congestionThreshold").doubleValue();
            if (congested)
                event.repetitionInterval = par("congestedRepetitionInterval");
            EV_INFO << "Brake warning CBR=" << ratio << " interval=" << event.repetitionInterval << "\n";
            // Only the deadline table changes. Keep the effective-ratio fallback
            // selected above for a missing or stale vehicle report.
            if (par("useLocalBusyRatioForDeadline").boolValue()) {
                const double local = source->getLocalChannelBusyRatio();
                congested = congested || (std::isfinite(local) && local >= par("congestionThreshold").doubleValue());
                EV_INFO << "Brake deadline localCBR=" << local << " busy=" << congested << "\n";
            }
        }
        if (cam)
            event.repetitionInterval = selectInterval(event.repetitionInterval, congested, sender);
        event.repetitionDuration = par("repetitionDuration");
        const auto limit = par("maxSubmissions").intValue();
        // DenmService excludes the endpoint. A cancellation is a separate submission.
        if (limit > 0 && event.repetitionInterval > SIMTIME_ZERO &&
                limit <= event.repetitionDuration.raw() / event.repetitionInterval.raw())
            event.repetitionDuration = event.repetitionInterval * limit;
        event.approachingPath = {{0, 0, 0}};
        action = getModuleFromPar<DenmService>(par("denmModule"), this)->trigger(event);
    }

  public:
    ~EmergencyBrakeApp() override
    {
        if (cam)
            cam->unsubscribe("camReceived", this);
        cancelAndDelete(timer);
    }
};

Define_Module(EmergencyBrakeApp);

} // namespace inet
