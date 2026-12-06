//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/DenmService.h"
#include "inet/common/ModuleAccess.h"

namespace inet {

class DenmEventSource : public SimpleModule
{
  protected:
    DenmService *denm = nullptr;
    cMessage *trigger = nullptr;

    virtual void initialize() override
    {
        SimpleModule::initialize();
        const simtime_t time = par("triggerTime");
        if (time >= SIMTIME_ZERO) {
            denm = getModuleFromPar<DenmService>(par("denmModule"), this);
            trigger = new cMessage("stationaryVehicleEvent");
            scheduleAt(time, trigger);
        }
    }

    virtual void handleMessage(cMessage *message) override
    {
        ASSERT(message == trigger);
        const auto radius = par("radius").intValue();
        const auto validity = par("validity").intValue();
        if (radius <= 0 || radius > UINT16_MAX || validity <= 0 || validity > 86400)
            throw cRuntimeError("Invalid DENM event radius or validity");
        DenmService::Event event;
        event.position.latitude = std::lround(1e7 * par("latitude").doubleValue());
        event.position.longitude = std::lround(1e7 * par("longitude").doubleValue());
        event.area.latitude = event.position.latitude;
        event.area.longitude = event.position.longitude;
        event.area.radius = radius;
        event.validityDuration = validity;
        event.approachingPath = {{0, -400, 0}};
        event.repetitionInterval = par("repetitionInterval");
        event.repetitionDuration = par("repetitionDuration");
        denm->trigger(event);
    }

  public:
    virtual ~DenmEventSource() { cancelAndDelete(trigger); }
};

Define_Module(DenmEventSource);

} // namespace inet
