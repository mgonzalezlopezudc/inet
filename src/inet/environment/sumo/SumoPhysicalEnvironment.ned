//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.environment.sumo;

import inet.environment.common.PhysicalEnvironment;

//
// Extends ~PhysicalEnvironment with dynamic vehicle obstacles from the active SUMO snapshot.
//
// Exposes each live vehicle from ~SumoScenarioManager alongside any static XML
// environment objects so radio obstacle loss and line-of-sight models account
// for moving traffic without requiring a GUI. Each passenger car is represented
// by an aluminium lower body cuboid (4.5 m x 1.82 m x 0.90 m) and a glass upper
// cabin cuboid (2.85 m x 1.55 m x 0.62 m) aligned to the vehicle's front-bumper
// position and heading. The vehicle list is refreshed whenever the snapshot time
// advances, and `objectCache` must remain unset because these objects move.
//
// @see ~PhysicalEnvironment, ~SumoScenarioManager
//
module SumoPhysicalEnvironment extends PhysicalEnvironment
{
    parameters:
        string sumoManagerModule = default("^.sumoManager"); // Module path of the coordinating ~SumoScenarioManager supplying live vehicle poses
        @class(SumoPhysicalEnvironment);
}
