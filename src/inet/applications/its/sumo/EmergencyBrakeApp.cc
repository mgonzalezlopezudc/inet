//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/DenmService.h"
#include "inet/common/ModuleAccess.h"
#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"

namespace inet {

class EmergencyBrakeApp : public SimpleModule
{
  protected:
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
        if (par("repetitionInterval").doubleValue() < 0 || par("repetitionDuration").doubleValue() < 0)
            throw cRuntimeError("Brake warning repetition times must be nonnegative");
        if (cancelAfter < SIMTIME_ZERO || cancelAfter >= SimTime(duration) ||
                (cancelAfter > SIMTIME_ZERO && cancelAfter < SimTime(1, SIMTIME_MS)))
            throw cRuntimeError("Cancellation must be disabled or at least 1 ms after braking and before expiry");
        if (radius < 1 || radius > 65535 || duration < 1 || duration > 86400)
            throw cRuntimeError("Invalid brake warning radius or duration");
        timer = new cMessage("brake");
        scheduleAt(par("brakeTime"), timer);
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
        const auto position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        DenmService::Event event;
        event.position = its::ReferencePosition::fromGeographic(position->sample().geographicPosition);
        event.area.latitude = event.position.latitude;
        event.area.longitude = event.position.longitude;
        event.area.distanceA = par("radius").intValue();
        event.validityDuration = par("duration").intValue();
        // ETSI ITS CDD V2.4.1, DangerousSituationSubCauseCode.
        event.cause = 99;
        event.subCause = 1;
        event.repetitionInterval = par("repetitionInterval");
        event.repetitionDuration = par("repetitionDuration");
        event.approachingPath = {{0, 0, 0}};
        action = getModuleFromPar<DenmService>(par("denmModule"), this)->trigger(event);
    }

  public:
    ~EmergencyBrakeApp() override { cancelAndDelete(timer); }
};

Define_Module(EmergencyBrakeApp);

} // namespace inet
