// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_COOPERATIVEWAYPOINTMOBILITY_H
#define __INET_COOPERATIVEWAYPOINTMOBILITY_H

#include "inet/mobility/base/MobilityBase.h"

namespace inet {

/**
 * A commandable point vehicle with instantaneous heading and speed changes.
 */
class INET_API CooperativeWaypointMobility : public MobilityBase
{
  protected:
    Coord startPosition;
    Coord target;
    Coord sampledPosition;
    Coord velocity = Coord::ZERO;
    simtime_t legStart;
    simtime_t legEnd;
    double speed = 0;
    cMessage *arrivalTimer = nullptr;
    simsignal_t reachedSignal = SIMSIGNAL_NULL;

    virtual void initialize(int stage) override;
    virtual void initializePosition() override;
    virtual void handleSelfMessage(cMessage *msg) override;
    Coord positionAt(simtime_t time) const;
    void validatePosition(const Coord& position) const;
    void stopAtCurrentPosition();

  public:
    virtual ~CooperativeWaypointMobility();
    void moveTo(const Coord& position);
    void moveBy(const Coord& displacement);
    void hold();
    virtual double getMaxSpeed() const override { return speed; }
    virtual const Coord& getCurrentPosition() override;
    virtual const Coord& getCurrentVelocity() override { return velocity; }
    virtual const Coord& getCurrentAcceleration() override { return Coord::ZERO; }
    virtual const Quaternion& getCurrentAngularPosition() override { return lastOrientation; }
    virtual const Quaternion& getCurrentAngularVelocity() override { return Quaternion::IDENTITY; }
    virtual const Quaternion& getCurrentAngularAcceleration() override { return Quaternion::IDENTITY; }
};

} // namespace inet

#endif
