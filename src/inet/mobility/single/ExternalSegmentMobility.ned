// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.mobility.single;

import inet.mobility.base.MovingMobilityBase;

// Piecewise linear scene motion with externally supplied segment boundaries.
simple ExternalSegmentMobility extends MovingMobilityBase
{
    parameters:
        double initialX @unit(m) = default(nan m); // Initial scene x coordinate.
        double initialY @unit(m) = default(nan m); // Initial scene y coordinate.
        double initialZ @unit(m) = default(nan m); // Initial scene z coordinate.
        double initialVelocityX @unit(mps) = default(nan mps); // Velocity along the scene x axis during the first segment.
        double initialVelocityY @unit(mps) = default(nan mps); // Velocity along the scene y axis during the first segment.
        double initialYaw @unit(deg) = default(nan deg); // Initial body orientation about the vertical axis in degrees.
        int initialDurationTicks = default(0); // Length of the first segment in simulation ticks.
        double maxSpeed @unit(mps) = default(nan mps); // Upper bound on the speed of each externally supplied segment.
        faceForward = false;
        @class(ExternalSegmentMobility);
        @display("i=block/rightarrow");
}
