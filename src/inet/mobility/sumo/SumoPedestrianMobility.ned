//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.mobility.sumo;

import inet.mobility.base.MobilityBase;

//
// Mobility model that tracks the pose and velocity of a bound SUMO pedestrian.
//
// Binds to the named person in ~SumoScenarioManager (which must enable
// `observePedestrians`) and updates its Cartesian position, yaw orientation
// (converted from SUMO's clockwise-from-north heading), and 3D walking velocity
// discretely at each SUMO step boundary. Acceleration is reported as zero.
//
// The inherited `coordinateSystemModule` parameter is cleared to `""` because
// SUMO already reports metric Cartesian coordinates.
//
// @see ~SumoScenarioManager, ~SumoMobility, ~SumoNodeManager, ~MobilityBase
//
simple SumoPedestrianMobility extends MobilityBase
{
    parameters:
        string sumoManagerModule; // Module path of the coordinating ~SumoScenarioManager (must enable observePedestrians)
        string personId; // Non-empty SUMO person identifier bound to this mobility module
        double maxSpeed @unit(mps); // Finite nonnegative upper speed bound enforced at each step and used by the radio medium
        double initialX @unit(m) = default(0m); // Initial X coordinate used before a live SUMO pedestrian sample is available
        double initialY @unit(m) = default(0m); // Initial Y coordinate used before a live SUMO pedestrian sample is available
        double initialZ @unit(m) = default(0m); // Initial Z coordinate used before a live SUMO pedestrian sample is available
        double initialHeading @unit(deg) = default(0deg); // Initial INET yaw angle before the first SUMO sample is applied
        double initialElevation @unit(deg) = 0deg; // Initial pitch/elevation angle (fixed at 0deg)
        double initialBank @unit(deg) = 0deg; // Initial roll/bank angle (fixed at 0deg)
        coordinateSystemModule = ""; // Disabled because SUMO reports metric Cartesian coordinates
        @class(SumoPedestrianMobility);
}
