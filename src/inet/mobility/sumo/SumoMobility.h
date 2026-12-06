//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOMOBILITY_H
#define __INET_SUMOMOBILITY_H

#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/base/MobilityBase.h"
#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

class SumoScenarioManager;

class INET_API SumoMobility : public MobilityBase
{
    friend class SumoScenarioManager;

  protected:
    ModuleRefByPar<SumoScenarioManager> manager;
    std::string vehicleId;
    Coord velocity = Coord::ZERO;
    Coord acceleration = Coord::ZERO;
    double maxSpeed = 0;

    virtual void initialize(int stage) override;
    virtual void initializePosition() override;
    virtual void handleSelfMessage(cMessage *message) override;

    bool updateFromSnapshot(const SumoVehicleState *state);

  public:
    virtual ~SumoMobility() override;
    void unbind();
    // Queue a speed override for this live vehicle at a traffic step boundary.
    void requestSpeed(double speed);
    // Return speed control to SUMO at a traffic step boundary.
    void releaseSpeedControl();
    bool hasLiveSample() const;
    std::optional<SumoVehicleApproach> getApproach() const;
    void requestRoute(const std::vector<std::string>& edges);
    virtual double getMaxSpeed() const override { return maxSpeed; }
    virtual bool isPositionContinuous() const override { return false; }
    virtual const Coord& getCurrentPosition() override { return lastPosition; }
    virtual const Coord& getCurrentVelocity() override { return velocity; }
    virtual const Coord& getCurrentAcceleration() override { return acceleration; }
    virtual const Quaternion& getCurrentAngularPosition() override { return lastOrientation; }
    virtual const Quaternion& getCurrentAngularVelocity() override { return Quaternion::IDENTITY; }
    virtual const Quaternion& getCurrentAngularAcceleration() override { return Quaternion::IDENTITY; }
};

} // namespace inet

#endif
