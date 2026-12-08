//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.tests.flexray;

import inet.common.scenario.ScenarioManager;
import inet.linklayer.flexray.FlexRayClusterConfiguration;
import inet.node.flexray.FlexRayNode;
import inet.physicallayer.wired.common.WireJunction;
import inet.physicallayer.wired.flexray.FlexRayActiveStar;
import inet.physicallayer.wired.flexray.FlexRayWire;

network FlexRayStarTestNetwork
{
    parameters:
        int numNodes = default(3);
        bool mixed = default(false);
        bool hasScenarioManager = default(false);
    submodules:
        configuration: FlexRayClusterConfiguration;
        scenarioManager: ScenarioManager if hasScenarioManager;
        node[numNodes]: FlexRayNode {
            configurationModule = "^.configuration";
            hasChannelB = parent.mixed;
        }
        star: FlexRayActiveStar;
        tap[numNodes]: WireJunction if mixed;
    connections allowunconnected:
        for i = 0..numNodes-1 {
            node[i].channelA <--> FlexRayWire { delay = 75ns; } <--> star.branch++ if !mixed;
            node[i].channelA <--> FlexRayWire <--> tap[i].port++ if mixed;
            node[i].channelB <--> FlexRayWire { delay = 75ns; } <--> star.branch++ if mixed;
        }
        for i = 0..numNodes-2 {
            tap[i].port++ <--> FlexRayWire { delay = 125ns; } <--> tap[i+1].port++ if mixed;
        }
}
