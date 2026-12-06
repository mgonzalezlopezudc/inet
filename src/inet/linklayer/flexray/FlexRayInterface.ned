//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.flexray;

import inet.common.Module;
import inet.physicallayer.wired.flexray.FlexRayPhy;

// One controller with an independently wired PHY for each attached channel.
module FlexRayInterface extends Module
{
    parameters:
        string configurationModule;
        string nodeName;
        string clockModule;
        bool hasChannelA;
        bool hasChannelB;
        bool initiallyAwake;
    gates:
        input hostIn;
        output hostOut;
        inout channelA;
        inout channelB;
    submodules:
        controller: FlexRayController {
            configurationModule = parent.configurationModule;
            nodeName = parent.nodeName;
            clockModule = parent.clockModule;
            initiallyAwake = parent.initiallyAwake;
        }
        phyA: FlexRayPhy if hasChannelA {
            channelName = "A";
            clockModule = parent.clockModule;
            initiallyAwake = parent.initiallyAwake;
        }
        phyB: FlexRayPhy if hasChannelB {
            channelName = "B";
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
