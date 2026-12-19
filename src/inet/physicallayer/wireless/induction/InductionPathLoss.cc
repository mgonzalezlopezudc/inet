// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_underwater
 *
 * Ideal coaxial magnetic induction with uniform flux across a small pickup.
 */
class InductionPathLoss : public PathLossBase
{
  protected:
    double sourceRadius = NaN;
    double pickupRadius = NaN;
    double coupling = NaN;
    double powerAttenuation = NaN;

    virtual void initialize(int stage) override
    {
        PathLossBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            sourceRadius = par("sourceRadius");
            pickupRadius = par("pickupRadius");
            powerAttenuation = par("powerAttenuation");
            const double drive = par("driveResistance");
            const double load = par("loadResistance");
            const auto sourceTurns = par("sourceTurns").intValue();
            const auto pickupTurns = par("pickupTurns").intValue();
            for (double value : {sourceRadius, pickupRadius, drive, load})
                if (!(value > 0) || !std::isfinite(value))
                    throw cRuntimeError("Loop radii and resistances must be finite and positive");
            if (sourceTurns < 1 || pickupTurns < 1 || !std::isfinite(powerAttenuation) || powerAttenuation < 0)
                throw cRuntimeError("Expected positive turn counts and finite nonnegative power attenuation");
            // Group the distance-independent factors of 2 pi f M / sqrt(Rdrive Rload).
            constexpr double permeability = 4e-7 * M_PI;
            coupling = M_PI * M_PI * permeability * sourceTurns * pickupTurns *
                    pickupRadius * pickupRadius * sourceRadius * sourceRadius / std::sqrt(drive) / std::sqrt(load);
            if (!(coupling > 0) || !std::isfinite(coupling))
                throw cRuntimeError("Induction coupling is outside the representable range");
        }
    }

  public:
    virtual double computeDistancePathLoss(mps, Hz frequency, m distance) const override
    {
        if (!std::isfinite(distance.get()) || distance < m(0) || !std::isfinite(frequency.get()) || frequency <= Hz(0))
            throw cRuntimeError("Induction requires finite nonnegative range and finite positive frequency");
        const double radius = std::hypot(sourceRadius, distance.get());
        if (pickupRadius > 0.1 * radius)
            throw cRuntimeError("Pickup radius exceeds the small-loop approximation");
        const double ratio = coupling * frequency.get() / radius / radius / radius;
        const double gain = ratio * ratio * std::exp(-powerAttenuation * distance.get());
        if (!(gain >= 0 && gain <= 1))
            throw cRuntimeError("Induction gain outside [0,1], check weak coupling assumptions");
        return gain;
    }

    virtual m computeRange(mps, Hz, double) const override { return m(NaN); }
};

Define_Module(InductionPathLoss);

} // namespace inet::physicallayer
