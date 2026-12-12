//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.node.flexray;

import inet.clock.model.OscillatorBasedClock;
import inet.clock.oscillator.ConstantDriftOscillator;
import inet.common.MessageDispatcher;
import inet.linklayer.flexray.FlexRayInterface;
import inet.linklayer.flexray.contract.IFlexRayHost;
import inet.networklayer.common.InterfaceTable;
import inet.node.base.NodeBase;

// FlexRay ECU with a local oscillator and a dispatcher for its host endpoint.
module FlexRayNode extends NodeBase
{
    parameters:
        string configurationModule;
        string configurationPath = absPath(configurationModule);
        string nodeName = default(fullName());
        bool hasChannelA = default(true);
        bool hasChannelB = default(false);
        bool initiallyAwake = default(true);
        string localClockPath = absPath(".clock");
        clock.typename = default("OscillatorBasedClock");
        clock.oscillator.typename = default("ConstantDriftOscillator");
        clock.oscillator.nominalTickLength = default(25ns);
    gates:
        inout channelA;
        inout channelB;
    submodules:
        host: <default("")> like IFlexRayHost if typename != "";
        interfaceTable: InterfaceTable;
        dispatcher: MessageDispatcher {
            interfaceTableModule = "^.interfaceTable";
        }
        flexray: FlexRayInterface {
            configurationModule = parent.configurationPath;
            nodeName = parent.nodeName;
            clockModule = parent.localClockPath;
            hasChannelA = parent.hasChannelA;
            hasChannelB = parent.hasChannelB;
            initiallyAwake = parent.initiallyAwake;
        }
    connections allowunconnected:
        host.flexrayOut --> dispatcher.in++ if exists(host);
        dispatcher.out++ --> host.flexrayIn if exists(host);
        dispatcher.out++ --> flexray.hostIn;
        flexray.hostOut --> dispatcher.in++ if exists(host);
        channelA <--> flexray.channelA if hasChannelA;
        channelB <--> flexray.channelB if hasChannelB;
}
