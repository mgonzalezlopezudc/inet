//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.tests.flexray;

import inet.common.scenario.ScenarioManager;
import inet.linklayer.flexray.FlexRayClusterConfiguration;
import inet.node.flexray.FlexRayNode;
import inet.physicallayer.wired.flexray.FlexRayFaultLink;
import inet.physicallayer.wired.flexray.FlexRayWire;

module FlexRayFaultLinkPair
{
    parameters:
        bool dualChannel = default(true);
        bool useFaultLinkA = default(true);
        bool useFaultLinkB = default(false);
        double delayA @unit(s) = default(125ns);
        double delayB @unit(s) = default(250ns);
    submodules:
        configuration: FlexRayClusterConfiguration;
        node[2]: FlexRayNode {
            configurationModule = "^.configuration";
            hasChannelB = parent.dualChannel;
        }
        faultLinkA: FlexRayFaultLink if useFaultLinkA {
            gates:
                port[2];
        }
        faultLinkB: FlexRayFaultLink if useFaultLinkB {
            gates:
                port[2];
        }
    connections allowunconnected:
        node[0].channelA <--> FlexRayWire { delay = parent.delayA; } <--> node[1].channelA if !useFaultLinkA;
        node[0].channelA <--> FlexRayWire { delay = parent.delayA; } <--> faultLinkA.port[0] if useFaultLinkA;
        faultLinkA.port[1] <--> FlexRayWire <--> node[1].channelA if useFaultLinkA;

        node[0].channelB <--> FlexRayWire { delay = parent.delayB; } <--> node[1].channelB if dualChannel && !useFaultLinkB;
        node[0].channelB <--> FlexRayWire { delay = parent.delayB; } <--> faultLinkB.port[0] if dualChannel && useFaultLinkB;
        faultLinkB.port[1] <--> FlexRayWire <--> node[1].channelB if dualChannel && useFaultLinkB;
}

network FlexRayFaultLinkTestNetwork
{
    parameters:
        bool dualChannel = default(true);
        bool useFaultLinkA = default(true);
        bool useFaultLinkB = default(false);
        bool hasScenarioManager = default(true);
        double delayA @unit(s) = default(125ns);
        double delayB @unit(s) = default(250ns);
    submodules:
        scenarioManager: ScenarioManager if hasScenarioManager;
        pair: FlexRayFaultLinkPair {
            dualChannel = parent.dualChannel;
            useFaultLinkA = parent.useFaultLinkA;
            useFaultLinkB = parent.useFaultLinkB;
            delayA = parent.delayA;
            delayB = parent.delayB;
        }
}
