//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.mobility.sumo;

import inet.mobility.base.MobilityBase;

//
// Mobility model that tracks the pose and kinematics of a bound SUMO vehicle.
//
// Binds to the named vehicle in ~SumoScenarioManager during initialization and
// updates its Cartesian position (SUMO front-bumper center in metres), yaw
// orientation (converted from SUMO's clockwise-from-north heading), 3D velocity,
// and 3D longitudinal acceleration discretely at each SUMO step boundary.
// Applications can query the live sample or upcoming-signal approach context
// and queue speed overrides or route changes through this module.
//
// The inherited `coordinateSystemModule` parameter is cleared to `""` because
// SUMO already reports metric Cartesian coordinates.
//
// @see ~SumoScenarioManager, ~SumoPedestrianMobility, ~SumoNodeManager, ~MobilityBase
//
simple SumoMobility extends MobilityBase
{
    parameters:
        string sumoManagerModule; // Module path of the coordinating ~SumoScenarioManager
        string vehicleId; // Non-empty SUMO vehicle identifier bound to this mobility module
        double maxSpeed @unit(mps); // Finite nonnegative upper speed bound enforced at each step and used by the radio medium
        double initialX @unit(m); // Initial X coordinate used before a live SUMO vehicle sample is available
        double initialY @unit(m); // Initial Y coordinate used before a live SUMO vehicle sample is available
        double initialZ @unit(m) = 0m; // Initial Z coordinate (fixed at 0m for planar SUMO vehicle motion)
        double initialHeading @unit(deg) = default(0deg); // Initial INET yaw angle before the first SUMO sample is applied
        double initialElevation @unit(deg) = 0deg; // Initial pitch/elevation angle (fixed at 0deg)
        double initialBank @unit(deg) = 0deg; // Initial roll/bank angle (fixed at 0deg)
        coordinateSystemModule = ""; // Disabled because SUMO reports metric Cartesian coordinates
        @class(SumoMobility);
}
