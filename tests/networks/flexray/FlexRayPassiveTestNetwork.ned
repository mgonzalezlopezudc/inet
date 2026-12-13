//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.tests.flexray;

import inet.common.scenario.ScenarioManager;
import inet.linklayer.flexray.FlexRayClusterConfiguration;
import inet.node.flexray.FlexRayNode;
import inet.physicallayer.wired.common.WireJunction;
import inet.physicallayer.wired.flexray.FlexRayWire;

// Two or three ECUs on a passive trunk.
network FlexRayPassiveTestNetwork
{
    parameters:
        int numNodes = default(2);
        bool dualChannel = default(false);
        bool hasScenarioManager = default(false);
        double delayA @unit(s) = default(125ns);
        double delayB @unit(s) = default(250ns);
    submodules:
        configuration: FlexRayClusterConfiguration;
        scenarioManager: ScenarioManager if hasScenarioManager;
        node[numNodes]: FlexRayNode {
            configurationModule = "^.configuration";
            hasChannelB = default(parent.dualChannel);
        }
        tapA[numNodes]: WireJunction;
        tapB[numNodes]: WireJunction if dualChannel;
    connections allowunconnected:
        for i = 0..numNodes-1 {
            node[i].channelA <--> FlexRayWire <--> tapA[i].port++ if node[i].hasChannelA;
            node[i].channelB <--> FlexRayWire <--> tapB[i].port++ if dualChannel && node[i].hasChannelB;
        }
        for i = 0..numNodes-2 {
            tapA[i].port++ <--> FlexRayWire { delay = parent.delayA; } <--> tapA[i+1].port++;
            tapB[i].port++ <--> FlexRayWire { delay = parent.delayB; } <--> tapB[i+1].port++ if dualChannel;
        }
}
