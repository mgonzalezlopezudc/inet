//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <cmath>

#include "inet/applications/its/DenmService.h"
#include "inet/common/ModuleAccess.h"

namespace inet {

/**
 * Scheduled traffic-event generator that triggers a stationary-vehicle DENM via DenmService.
 *
 * Reads geographic coordinates, GeoBroadcast area geometry, validity, and
 * repetition parameters from NED parameters and submits an event at @c triggerTime.
 */
class DenmEventSource : public SimpleModule
{
  protected:
    DenmService *denm = nullptr;   ///< Target DenmService module used to originate the event.
    cMessage *trigger = nullptr;   ///< Self-message scheduled for @c triggerTime to fire the event.

    /**
     * Schedules the one-shot event trigger timer if @c triggerTime is non-negative.
     */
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

    /**
     * Validates NED event geometry and triggers a stationary-vehicle DENM on timer expiry.
     *
     * @param message Trigger self-message.
     */
    virtual void handleMessage(cMessage *message) override
    {
        ASSERT(message == trigger);
        const auto shape = par("destinationShape").stdstringValue();
        const auto distanceA = par(shape == "circle" ? "radius" : "distanceA").intValue();
        const auto distanceB = shape == "circle" ? 0 : par("distanceB").intValue();
        const auto angle = shape == "circle" ? 0 : par("azimuth").intValue();
        const auto validity = par("validity").intValue();
        if (distanceA <= 0 || distanceA > UINT16_MAX || distanceB < 0 || distanceB > distanceA ||
            (shape != "circle" && distanceB == 0) || angle < 0 || angle >= 360 || validity <= 0 || validity > 86400)
            throw cRuntimeError("Invalid DENM destination dimensions, azimuth or validity");
        DenmService::Event event;
        if (shape == "rectangle")
            event.area.shape = GEO_NETWORKING_RECTANGLE;
        else if (shape == "ellipse")
            event.area.shape = GEO_NETWORKING_ELLIPSE;
        else if (shape != "circle")
            throw cRuntimeError("Unknown DENM destination shape: %s", shape.c_str());
        const auto latitude = par("latitude").doubleValue();
        const auto longitude = par("longitude").doubleValue();
        if (!std::isfinite(latitude) || !std::isfinite(longitude) || std::abs(latitude) > 90 || std::abs(longitude) > 180)
            throw cRuntimeError("DENM event coordinates must be finite and within latitude [-90, 90] and longitude [-180, 180] degrees");
        event.position.latitude = std::lround(1e7 * latitude);
        event.position.longitude = std::lround(1e7 * longitude);
        event.area.latitude = event.position.latitude;
        event.area.longitude = event.position.longitude;
        event.area.distanceA = distanceA;
        event.area.distanceB = distanceB;
        event.area.angle = angle;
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
