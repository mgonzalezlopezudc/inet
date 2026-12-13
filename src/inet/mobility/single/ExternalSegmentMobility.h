// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_EXTERNALSEGMENTMOBILITY_H
#define __INET_EXTERNALSEGMENTMOBILITY_H

#include "inet/mobility/base/MovingMobilityBase.h"

namespace inet {

/**
 * @ingroup maritime_surface
 *
 * Advances a vessel on piecewise linear segments supplied by an external controller. Prepare all
 * updates at the same tick, install them, then publish to let listeners observe a consistent fleet.
 */
class INET_API ExternalSegmentMobility : public MovingMobilityBase
{
  public:
    /** Captures position, velocity and yaw in degrees at a segment boundary. */
    struct BoundaryState {
        Coord position;
        Coord velocity;
        double yawDeg = 0;
    };

    /** Defines linear motion from the initial state over one simulation time interval. */
    struct Segment {
        BoundaryState state;
        simtime_t start;
        simtime_t end;
    };

  protected:
    Segment segment;
    double maxSpeed = 0;

    virtual void initialize(int stage) override;
    virtual void setInitialPosition() override;
    virtual void initializeOrientation() override;
    virtual void move() override;

    Coord positionAt(simtime_t time) const;
    void validateSegment(const Segment& candidate) const;

  public:
    virtual double getMaxSpeed() const override { return maxSpeed; }

    /**
     * Read the vessel state at the start or end of the current segment. A mid-segment query raises
     * an error.
     */
    BoundaryState getBoundaryState() const;
    /**
     * Validate a proposed motion from the current boundary without publishing a change. Yaw is in
     * degrees.
     */
    Segment prepareSegment(const Coord& velocity, double yawDeg, simtime_t duration) const;
    /// Install only a value returned by prepareSegment() for this module and tick.
    void installSegment(const Segment& prepared);
    /** Notify mobility listeners after all related segments have been installed. */
    void publishSegment();
};

} // namespace inet

#endif
