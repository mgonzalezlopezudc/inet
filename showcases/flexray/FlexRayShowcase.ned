//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.flexray;

import inet.common.scenario.ScenarioManager;
import inet.examples.flexray.FlexRayCluster;

// Shared three-ECU cluster for the controlled FlexRay showcase configurations.
network FlexRayShowcase extends FlexRayCluster
{
    parameters:
        bool hasScenarioManager = default(false);
    submodules:
        scenarioManager: ScenarioManager if hasScenarioManager;
}
