//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <cmath>

#include "inet/applications/its/DenmService.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

/**
 * Vehicle-side closed-loop application translating accepted DENMs into SUMO speed overrides.
 *
 * Subscribes to @c denmReceived and @c denmExpired on DenmService and
 * @c mobilityStateChanged on SumoMobility, requesting @c warningSpeed when an
 * active hazard notification arrives and recording the vehicle's scalar speed
 * trajectory.
 */
class DenmHazardResponseApp : public SimpleModule, public cListener
{
  private:
    static const simsignal_t hazardReactionTriggeredSignal;
    static const simsignal_t hazardReactionClearedSignal;
    static const simsignal_t vehicleSpeedSignal;
    static const simsignal_t denmReceivedSignal;
    static const simsignal_t denmExpiredSignal;

    opp_component_ptr<cModule> denm;
    opp_component_ptr<SumoMobility> mobility;
    bool respondToHazard = true;
    double warningSpeed = 0;
    simtime_t releaseDelay;
    bool releaseOnCancelOrExpire = true;
    opp_component_ptr<ItsPosition> position;
    struct Reaction {
        simtime_t deadline;
        simtime_t detection;
        double initialSpeed;
    };
    std::map<its::DenmActionId, Reaction> reactions;
    cMessage *releaseTimer = nullptr;

    bool isAhead(const its::ReferencePosition& event) const
    {
        if (event.latitude > 900000000 || event.longitude > 1800000000)
            return false;
        const auto offset = position->toScene(GeoCoord(deg(event.latitude * 1e-7), deg(event.longitude * 1e-7), m(0))) -
                mobility->getCurrentPosition();
        const auto direction = mobility->getCurrentAngularPosition().rotate(Coord::X_AXIS);
        return direction.x * offset.x + direction.y * offset.y >= 0 &&
                std::abs(direction.x * offset.y - direction.y * offset.x) <= par("lateralTolerance").doubleValue();
    }

    void updateReactions()
    {
        cancelEvent(releaseTimer);
        if (reactions.empty()) {
            mobility->releaseSpeedLimit(this);
            emit(hazardReactionClearedSignal, 1L);
        }
        else if (releaseDelay > SIMTIME_ZERO) {
            auto next = SimTime::getMaxTime();
            for (const auto& entry : reactions)
                next = std::min(next, entry.second.deadline);
            scheduleAt(next, releaseTimer);
        }
        emit(registerSignal("activeHazards"), static_cast<long>(reactions.size()));
    }

  protected:
    void initialize() override
    {
        SimpleModule::initialize();
        denm = getModuleFromPar<cModule>(par("denmModule"), this);
        mobility = getModuleFromPar<SumoMobility>(par("mobilityModule"), this);
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        const double tolerance = par("lateralTolerance");
        if (!std::isfinite(tolerance) || tolerance < 0)
            throw cRuntimeError("Invalid lateral tolerance");
        respondToHazard = par("respondToHazard");
        warningSpeed = par("warningSpeed");
        releaseDelay = par("releaseDelay");
        releaseOnCancelOrExpire = par("releaseOnCancelOrExpire");
        if (!std::isfinite(warningSpeed) || warningSpeed < 0 || releaseDelay < SIMTIME_ZERO)
            throw cRuntimeError("Invalid DenmHazardResponseApp parameters");
        releaseTimer = new cMessage("releaseHazardSpeed");
        denm->subscribe(denmReceivedSignal, this);
        denm->subscribe(denmExpiredSignal, this);
        mobility->subscribe(IMobility::mobilityStateChangedSignal, this);
    }

    void handleMessage(cMessage *message) override
    {
        if (message == releaseTimer) {
            for (auto it = reactions.begin(); it != reactions.end(); )
                if (it->second.deadline <= simTime())
                    it = reactions.erase(it);
                else
                    ++it;
            updateReactions();
        }
        else
            throw cRuntimeError("Unexpected message '%s'", message->getName());
    }

    void receiveSignal(cComponent *, simsignal_t signal, cObject *object, cObject *) override
    {
        Enter_Method_Silent();
        if (signal == IMobility::mobilityStateChangedSignal) {
            if (!mobility || !mobility->hasLiveSample())
                return;
            const auto speed = mobility->getCurrentVelocity().length();
            emit(vehicleSpeedSignal, speed);
            for (auto& entry : reactions) {
                auto& reaction = entry.second;
                if (reaction.initialSpeed > warningSpeed && speed < reaction.initialSpeed - 1e-6) {
                    emit(registerSignal("hazardResponseDelay"), simTime() - reaction.detection);
                    reaction.initialSpeed = -1;
                }
            }
            return;
        }
        if (signal != denmReceivedSignal)
            return;
        const auto *packet = check_and_cast<const Packet *>(object);
        const auto decoded = its::Denm::decode(packet->peekDataAsBytes()->getBytes());
        if (decoded.cancellation) {
            if (releaseOnCancelOrExpire && reactions.erase(decoded.actionId))
                updateReactions();
            return;
        }
        if (!respondToHazard || !mobility->hasLiveSample() || reactions.count(decoded.actionId) ||
                (par("aheadOnly").boolValue() && !isAhead(decoded.eventPosition)))
            return;
        const auto detection = position->toSimulationTime(decoded.detectionTime);
        reactions.emplace(decoded.actionId, Reaction{simTime() + releaseDelay, detection, mobility->getCurrentVelocity().length()});
        emit(registerSignal("hazardReceptionDelay"), simTime() - detection);
        if (reactions.size() == 1) {
            mobility->requestSpeedLimit(this, warningSpeed);
            emit(hazardReactionTriggeredSignal, warningSpeed);
        }
        updateReactions();
    }

    void receiveSignal(cComponent *, simsignal_t signal, intval_t, cObject *details) override
    {
        Enter_Method_Silent();
        if (signal == denmExpiredSignal && releaseOnCancelOrExpire &&
                reactions.erase(check_and_cast<DenmService::Expiration *>(details)->actionId))
            updateReactions();
    }

  public:
    ~DenmHazardResponseApp() override
    {
        if (denm) {
            denm->unsubscribe(denmReceivedSignal, this);
            denm->unsubscribe(denmExpiredSignal, this);
        }
        if (mobility)
            mobility->unsubscribe(IMobility::mobilityStateChangedSignal, this);
        cancelAndDelete(releaseTimer);
    }
};

Define_Module(DenmHazardResponseApp);

const simsignal_t DenmHazardResponseApp::hazardReactionTriggeredSignal = registerSignal("hazardReactionTriggered");
const simsignal_t DenmHazardResponseApp::hazardReactionClearedSignal = registerSignal("hazardReactionCleared");
const simsignal_t DenmHazardResponseApp::vehicleSpeedSignal = registerSignal("vehicleSpeed");
const simsignal_t DenmHazardResponseApp::denmReceivedSignal = registerSignal("denmReceived");
const simsignal_t DenmHazardResponseApp::denmExpiredSignal = registerSignal("denmExpired");

} // namespace inet
