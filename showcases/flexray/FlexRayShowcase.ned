//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.flexray;

import inet.common.scenario.ScenarioManager;
import inet.examples.flexray.FlexRayCluster;
import inet.visualizer.contract.IAutomotiveBusVisualizer;

// Shared three-ECU cluster for the controlled FlexRay showcase configurations.
network FlexRayShowcase extends FlexRayCluster
{
    parameters:
        bool hasScenarioManager = default(false);
    submodules:
        busVisualizer: <default("")> like IAutomotiveBusVisualizer if typename != "";
        scenarioManager: ScenarioManager if hasScenarioManager;
}
