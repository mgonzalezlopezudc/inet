//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <map>
#include <optional>

#include "inet/applications/its/DenmService.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

// Detects stopped vehicles from received CAMs. This is an observation-based
// heuristic; missing CAMs do not establish that a vehicle is moving.
class CamStoppedVehicleDetector : public SimpleModule, public cListener
{
  protected:
    struct Observation {
        std::optional<simtime_t> since;
        simtime_t last;
        simtime_t nextNotification;
        its::ReferencePosition position;
    };
    std::map<uint32_t, Observation> observations;
    opp_component_ptr<cModule> cam;
    opp_component_ptr<DenmService> denm;
    opp_component_ptr<ItsPosition> position;
    simtime_t minimumStoppedTime;
    simtime_t observationTimeout;
    intval_t minimumStoppedVehicles;
    double groupRadius;
    intval_t speedThreshold;
    intval_t validity;
    intval_t radius;

    virtual void initialize() override
    {
        SimpleModule::initialize();
        minimumStoppedTime = par("minimumStoppedTime");
        observationTimeout = par("observationTimeout");
        minimumStoppedVehicles = par("minimumStoppedVehicles");
        groupRadius = par("groupRadius");
        speedThreshold = par("speedThreshold").intValue();
        validity = par("validity").intValue();
        radius = par("radius").intValue();
        if (minimumStoppedTime < SIMTIME_ZERO || observationTimeout <= SIMTIME_ZERO || speedThreshold < 0 ||
            speedThreshold >= 16383 || validity < 1 || validity > 86400 || radius < 1 || radius > 65535 ||
            minimumStoppedVehicles < 1 || !std::isfinite(groupRadius) || groupRadius < 0)
            throw cRuntimeError("Invalid stopped vehicle detector parameters");
        cam = getModuleFromPar<cModule>(par("camModule"), this);
        denm = getModuleFromPar<DenmService>(par("denmModule"), this);
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        cam->subscribe("camReceived", this);
    }

    virtual void handleMessage(cMessage *message) override { throw cRuntimeError("Unexpected message %s", message->getName()); }

    Coord toScene(const its::ReferencePosition& point)
    {
        return position->toScene(GeoCoord(deg(1e-7 * point.latitude), deg(1e-7 * point.longitude), m(0)));
    }

    // Both ends of the interval must be observed. Time during a CAM gap
    // cannot promote a single old sample to a sustained stop.
    long countStops(const its::ReferencePosition& center)
    {
        const auto origin = toScene(center);
        long count = 0;
        for (const auto& [id, observation] : observations)
            if (observation.since && simTime() - observation.last <= observationTimeout &&
                observation.last - *observation.since >= minimumStoppedTime &&
                origin.distance(toScene(observation.position)) <= groupRadius)
                ++count;
        return count;
    }

    virtual void receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *) override
    {
        Enter_Method_Silent();
        const auto packet = check_and_cast<const Packet *>(value);
        const auto data = its::Cam::decode(packet->peekDataAsBytes()->getBytes());
        for (auto it = observations.begin(); it != observations.end(); ) {
            if (simTime() - it->second.last > observationTimeout && simTime() >= it->second.nextNotification)
                it = observations.erase(it);
            else
                ++it;
        }
        if (data.isRoadsideUnit() || data.speed == 16383 || data.speed > speedThreshold ||
            data.position.latitude < -900000000 || data.position.latitude > 900000000 ||
            data.position.longitude < -1800000000 || data.position.longitude > 1800000000) {
            if (auto it = observations.find(data.stationId); it != observations.end())
                it->second.since.reset();
            return;
        }
        auto it = observations.emplace(data.stationId, Observation{simTime(), simTime(), SIMTIME_ZERO, data.position}).first;
        auto& observation = it->second;
        if (!observation.since || simTime() - observation.last > observationTimeout) {
            observation.since = simTime();
            observation.position = data.position;
        }
        const auto previousPosition = observation.position;
        observation.position = data.position;
        observation.last = simTime();
        if (simTime() - *observation.since < minimumStoppedTime)
            return;
        const auto count = countStops(data.position);
        emit(registerSignal("nearbyStoppedVehicles"), count);
        if (count >= minimumStoppedVehicles && simTime() >= observation.nextNotification) {
            DenmService::Event event;
            event.position = data.position;
            event.area.latitude = data.position.latitude;
            event.area.longitude = data.position.longitude;
            event.area.distanceA = radius;
            event.validityDuration = validity;
            event.subCause = 0; // A low CAM speed alone cannot identify a breakdown.
            // The codec requires one trace point. Use the previous observed
            // location, with the ASN.1 unavailable value for unrepresentable offsets.
            auto delta = [](int64_t previous, int64_t current) -> int32_t {
                const auto offset = previous - current;
                return std::abs(offset) > 131071 ? 131072 : offset;
            };
            event.approachingPath = {{delta(previousPosition.latitude, data.position.latitude),
                                      delta(previousPosition.longitude, data.position.longitude), 12800}};
            denm->trigger(event);
            observation.nextNotification = simTime() + SimTime(validity);
        }
    }

  public:
    virtual ~CamStoppedVehicleDetector() { if (cam) cam->unsubscribe("camReceived", this); }
};

Define_Module(CamStoppedVehicleDetector);

} // namespace inet
