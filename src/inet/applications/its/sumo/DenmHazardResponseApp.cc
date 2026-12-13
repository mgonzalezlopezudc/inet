//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <cmath>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/mobility/sumo/SumoMobility.h"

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
    bool reacting = false;
    cMessage *releaseTimer = nullptr;

    void clearReaction()
    {
        if (!reacting)
            return;
        reacting = false;
        cancelEvent(releaseTimer);
        if (mobility && mobility->hasLiveSample())
            mobility->releaseSpeedControl();
        emit(hazardReactionClearedSignal, static_cast<long>(1));
    }

  protected:
    void initialize() override
    {
        SimpleModule::initialize();
        denm = getModuleFromPar<cModule>(par("denmModule"), this);
        mobility = getModuleFromPar<SumoMobility>(par("mobilityModule"), this);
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
        if (message == releaseTimer)
            clearReaction();
        else
            throw cRuntimeError("Unexpected message '%s'", message->getName());
    }

    void receiveSignal(cComponent *, simsignal_t signal, cObject *object, cObject *) override
    {
        Enter_Method_Silent();
        if (signal == IMobility::mobilityStateChangedSignal) {
            if (mobility)
                emit(vehicleSpeedSignal, mobility->getCurrentVelocity().length());
            return;
        }
        if (signal != denmReceivedSignal)
            return;
        const auto *packet = check_and_cast<const Packet *>(object);
        const auto decoded = its::Denm::decode(packet->peekDataAsBytes()->getBytes());
        if (decoded.cancellation) {
            if (releaseOnCancelOrExpire)
                clearReaction();
            return;
        }
        if (respondToHazard && !reacting) {
            reacting = true;
            if (mobility && mobility->hasLiveSample())
                mobility->requestSpeed(warningSpeed);
            emit(hazardReactionTriggeredSignal, warningSpeed);
            if (releaseDelay > SIMTIME_ZERO)
                rescheduleAt(simTime() + releaseDelay, releaseTimer);
        }
    }

    void receiveSignal(cComponent *, simsignal_t signal, intval_t, cObject *) override
    {
        Enter_Method_Silent();
        if (signal == denmExpiredSignal && releaseOnCancelOrExpire)
            clearReaction();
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
