// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>

#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/base/MobilityBase.h"

namespace inet::physicallayer {

/**
 * Periodically slews one antenna toward a designated peer, independently of
 * the vehicle body. Only angular changes consume modeled actuator energy.
 */
class OpticalTrackingMobility : public MobilityBase
{
  protected:
    ModuleRefByPar<IMobility> source;
    ModuleRefByPar<IMobility> target;
    cMessage *sample = nullptr;
    simtime_t interval;
    simtime_t acquisition;
    double radiansPerSecond = 0;
    double bias = 0;
    double cost = 0;
    double energy = 0;
    simsignal_t errorSignal = SIMSIGNAL_NULL;
    simsignal_t energySignal = SIMSIGNAL_NULL;

    virtual void initialize(int stage) override
    {
        MobilityBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            source.reference(this, "sourceMobility", true);
            target.reference(this, "targetMobility", true);
            interval = par("sampleInterval");
            acquisition = par("acquisitionDelay");
            radiansPerSecond = par("degreesPerSecond").doubleValue() * M_PI / 180;
            bias = par("headingBias");
            cost = par("joulesPerRadian");
            if (source.get() == this || target.get() == this || source.get() == target.get() ||
                interval <= SIMTIME_ZERO || acquisition < SIMTIME_ZERO ||
                !std::isfinite(radiansPerSecond) || radiansPerSecond < 0 ||
                !std::isfinite(bias) || !std::isfinite(cost) || cost < 0)
                throw cRuntimeError("Invalid optical tracking peers, timing, slew rate, bias or actuator cost");
            lastOrientation = Quaternion(1, 0, 0, 0);
            sample = new cMessage("optical tracking sample");
            // Samples at an observation boundary precede ordinary departures.
            sample->setSchedulingPriority(-1);
            errorSignal = registerSignal("pointingError");
            energySignal = registerSignal("steeringEnergy");
        }
        else if (stage == INITSTAGE_LAST) {
            lastOrientation = source->getCurrentAngularPosition();
            emit(energySignal, energy);
            scheduleAfter(acquisition + interval, sample);
        }
    }

    virtual void initializePosition() override {}

    virtual void handleSelfMessage(cMessage *msg) override
    {
        ASSERT(msg == sample);
        Coord ray = target->getCurrentPosition() - source->getCurrentPosition();
        if (ray.length() > 0) {
            ray.normalize();
            auto desired = Quaternion(Coord::Z_AXIS, bias).rotate(ray);
            auto axis = lastOrientation.rotate(Coord::X_AXIS);
            auto rotation = Quaternion::rotationFromTo(axis, desired);
            double angle = 2 * std::atan2(rotation.getV().length(), rotation.getS());
            double step = std::min(angle, radiansPerSecond * interval.dbl());
            if (step > 0 && angle > 0) {
                // Construct the exact bounded rotation. The general slerp helper
                // approximates small rotations with linear interpolation.
                lastOrientation = Quaternion(rotation.getV() / rotation.getV().length(), step) * lastOrientation;
                lastOrientation.normalize();
                energy += cost * step;
            }
            emit(errorSignal, std::acos(std::clamp(lastOrientation.rotate(Coord::X_AXIS) * ray, -1.0, 1.0)));
        }
        emit(energySignal, energy);
        emitMobilityStateChangedSignal();
        scheduleAfter(interval, sample);
    }

  public:
    virtual ~OpticalTrackingMobility() { cancelAndDelete(sample); }

    virtual double getMaxSpeed() const override { return source->getMaxSpeed(); }
    virtual const Coord& getConstraintAreaMax() const override { return source->getConstraintAreaMax(); }
    virtual const Coord& getConstraintAreaMin() const override { return source->getConstraintAreaMin(); }
    virtual const Coord& getCurrentPosition() override { return source->getCurrentPosition(); }
    virtual const Coord& getCurrentVelocity() override { return source->getCurrentVelocity(); }
    virtual const Coord& getCurrentAcceleration() override { return source->getCurrentAcceleration(); }
    virtual const Quaternion& getCurrentAngularPosition() override { return lastOrientation; }
    virtual const Quaternion& getCurrentAngularVelocity() override { return Quaternion::NIL; }
    virtual const Quaternion& getCurrentAngularAcceleration() override { return Quaternion::NIL; }
};

Define_Module(OpticalTrackingMobility);

} // namespace inet::physicallayer
