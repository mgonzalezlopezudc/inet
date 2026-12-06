//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOPEDESTRIANMOBILITY_H
#define __INET_SUMOPEDESTRIANMOBILITY_H

#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/base/MobilityBase.h"

namespace inet {

class SumoScenarioManager;
struct SumoPedestrianState;

class INET_API SumoPedestrianMobility : public MobilityBase
{
    friend class SumoScenarioManager;

  protected:
    ModuleRefByPar<SumoScenarioManager> manager;
    std::string personId;
    Coord velocity = Coord::ZERO;
    double maxSpeed = 0;

    virtual void initialize(int stage) override;
    virtual void initializePosition() override;
    virtual void handleSelfMessage(cMessage *message) override;
    bool updateFromSnapshot(const SumoPedestrianState *state);

  public:
    virtual ~SumoPedestrianMobility() override;
    void unbind();
    virtual double getMaxSpeed() const override { return maxSpeed; }
    virtual bool isPositionContinuous() const override { return false; }
    virtual const Coord& getCurrentPosition() override { return lastPosition; }
    virtual const Coord& getCurrentVelocity() override { return velocity; }
    virtual const Coord& getCurrentAcceleration() override { return Coord::ZERO; }
    virtual const Quaternion& getCurrentAngularPosition() override { return lastOrientation; }
    virtual const Quaternion& getCurrentAngularVelocity() override { return Quaternion::IDENTITY; }
    virtual const Quaternion& getCurrentAngularAcceleration() override { return Quaternion::IDENTITY; }
};

} // namespace inet

#endif
