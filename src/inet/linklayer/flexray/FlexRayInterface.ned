//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.flexray;

import inet.common.Module;
import inet.physicallayer.wired.flexray.FlexRayPhy;

//
// Compound FlexRay network interface combining one ~FlexRayController with an independent ~FlexRayPhy per attached channel.
//
// Instantiates a single `controller` submodule (~FlexRayController) and
// conditionally creates `phyA` (for Channel A when `hasChannelA` is `true`) and
// `phyB` (for Channel B when `hasChannelB` is `true`), forwarding the cluster
// configuration, node identity, local clock reference, and initial driver state
// to its submodules.
//
// @see ~FlexRayNode, ~FlexRayController, ~FlexRayPhy, ~FlexRayWire
//
module FlexRayInterface extends Module
{
    parameters:
        string configurationModule; // Path to the shared ~FlexRayClusterConfiguration module.
        string nodeName; // Node name matching a `<node>` entry in the cluster schedule.
        string clockModule; // Path to the node's ~OscillatorBasedClock module.
        bool hasChannelA; // Enables instantiation and wiring of the Channel A ~FlexRayPhy (`phyA`).
        bool hasChannelB; // Enables instantiation and wiring of the Channel B ~FlexRayPhy (`phyB`).
        bool initiallyAwake; // Whether attached channel bus drivers start awake (`true`) or asleep (`false`).
    gates:
        input hostIn; // Host-side input connected to `controller.hostIn`.
        output hostOut; // Host-side output connected from `controller.hostOut`.
        inout channelA; // Bidirectional wired physical connection for Channel A (used when `hasChannelA` is `true`).
        inout channelB; // Bidirectional wired physical connection for Channel B (used when `hasChannelB` is `true`).
    submodules:
        controller: FlexRayController {
            configurationModule = parent.configurationModule;
            nodeName = parent.nodeName;
            clockModule = parent.clockModule;
            initiallyAwake = parent.initiallyAwake;
        }
        phyA: FlexRayPhy if hasChannelA {
            clockModule = parent.clockModule;
            initiallyAwake = parent.initiallyAwake;
        }
        phyB: FlexRayPhy if hasChannelB {
            clockModule = parent.clockModule;
            initiallyAwake = parent.initiallyAwake;
        }
    connections allowunconnected:
        hostIn --> controller.hostIn;
        controller.hostOut --> hostOut;
        controller.phyOut[0] --> phyA.controllerIn if hasChannelA;
        phyA.controllerOut --> controller.phyIn[0] if hasChannelA;
        channelA <--> phyA.wire if hasChannelA;
        controller.phyOut[1] --> phyB.controllerIn if hasChannelB;
        phyB.controllerOut --> controller.phyIn[1] if hasChannelB;
        channelB <--> phyB.wire if hasChannelB;
}
