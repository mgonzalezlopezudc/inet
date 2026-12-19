// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_OCEANCURRENTMOBILITY_H
#define __INET_OCEANCURRENTMOBILITY_H

#include "inet/mobility/base/MovingMobilityBase.h"

namespace inet {

/**
 * 3D underwater mobility combining commanded vehicle propulsion with a
 * depth-stratified ocean current and optional tidal oscillation.
 */
class INET_API OceanCurrentMobility : public MovingMobilityBase
{
  protected:
    double speed = 0.0;
    Coord commandedVelocity = Coord::ZERO;
    double surfaceZ = 0.0;
    double surfaceCurrentX = 0.0;
    double surfaceCurrentY = 0.0;
    double currentDecayDepth = 50.0;
    double deepCurrentX = 0.0;
    double deepCurrentY = 0.0;
    double tidalAmplitudeX = 0.0;
    double tidalAmplitudeY = 0.0;
    double tidalPeriod = 44714.0;
    double heaveAmplitude = 0;
    double pitchAmplitude = 0;
    double waveRate = 0;
    Quaternion restingOrientation;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void initializePosition() override;
    virtual void orient() override;
    virtual void move() override;

  public:
    OceanCurrentMobility() = default;

    Coord computeCurrentVelocity(double depthMeters, double timeSec) const;
    virtual double getMaxSpeed() const override;
};

} // namespace inet

#endif
