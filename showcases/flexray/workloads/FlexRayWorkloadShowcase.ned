//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.flexray.workloads;

import inet.applications.flexray.measurement.FlexRayEventRecorder;
import inet.common.scenario.ScenarioManager;
import inet.linklayer.flexray.FlexRayClusterConfiguration;
import inet.node.flexray.FlexRayNode;
import inet.physicallayer.wired.flexray.FlexRayActiveStar;
import inet.physicallayer.wired.flexray.FlexRayFaultLink;
import inet.physicallayer.wired.flexray.FlexRayWire;

// Symmetric 3-ECU dual active-star FlexRay topology for phase, dynamic interference,
// buffering mode, and channel-redundancy workload studies.
network FlexRayWorkloadShowcase
{
    submodules:
        configuration: FlexRayClusterConfiguration;
        scenarioManager: ScenarioManager;
        recorder: FlexRayEventRecorder;
        node[3]: FlexRayNode {
            configurationModule = "^.configuration";
            hasChannelA = true;
            hasChannelB = true;
            hasStatus = true;
            initiallyAwake = true;
        }
        starA: FlexRayActiveStar {
            initiallyAsleep = false;
            forwardingDelay = 100ns;
        }
        starB: FlexRayActiveStar {
            initiallyAsleep = false;
            forwardingDelay = 100ns;
        }
        faultLinkA: FlexRayFaultLink {
            initiallyEnabled = true;
        }
    connections allowunconnected:
        for i = 0..1 {
            node[i].channelA <--> FlexRayWire { delay = 75ns; } <--> starA.branch++;
            node[i].channelB <--> FlexRayWire { delay = 75ns; } <--> starB.branch++;
        }
        starA.branch++ <--> FlexRayWire { delay = 0s; } <--> faultLinkA.port++;
        faultLinkA.port++ <--> FlexRayWire { delay = 75ns; } <--> node[2].channelA;
        node[2].channelB <--> FlexRayWire { delay = 75ns; } <--> starB.branch++;
}
