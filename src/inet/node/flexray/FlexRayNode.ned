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

//
// FlexRay Electronic Control Unit (ECU) node with a local drift-modeled oscillator, message dispatcher, host application, and FlexRay interface.
//
// Extends ~NodeBase with an ~OscillatorBasedClock driven by a
// ~ConstantDriftOscillator (25 ns nominal microtick), an ~InterfaceTable, a
// ~MessageDispatcher, an optional host application implementing ~IFlexRayHost
// (`host`), and a ~FlexRayInterface (`flexray`) supporting Channel A,
// Channel B, or dual-channel operation.
//
// @see ~FlexRayInterface, ~FlexRayController, ~FlexRayClusterConfiguration, ~IFlexRayHost, ~FlexRayDemoApp, ~OscillatorBasedClock, ~ConstantDriftOscillator
//
module FlexRayNode extends NodeBase
{
    parameters:
        string configurationModule; // Path (relative or absolute) to the shared ~FlexRayClusterConfiguration module.
        string configurationPath = absPath(configurationModule); // Resolved absolute path of `configurationModule` forwarded to submodules.
        string nodeName = default(fullName()); // Node identifier matching a `<node>` entry in the cluster schedule (defaults to `fullName()`).
        bool hasChannelA = default(true); // Enables attachment to FlexRay Channel A.
        bool hasChannelB = default(false); // Enables attachment to FlexRay Channel B.
        bool initiallyAwake = default(true); // Whether attached channel bus drivers start awake (`true`) or asleep awaiting remote wakeup (`false`).
        string localClockPath = absPath(".clock"); // Resolved absolute path to this node's `.clock` submodule.
        clock.typename = default("OscillatorBasedClock"); // Clock module type used for FlexRay microtick and cycle timing.
        clock.oscillator.typename = default("ConstantDriftOscillator"); // Oscillator type driving the local clock.
        clock.oscillator.nominalTickLength = default(25ns); // Nominal oscillator microtick duration required by the FlexRay controller and PHY.
    gates:
        inout channelA; // Bidirectional physical wire interface for FlexRay Channel A (active when `hasChannelA` is `true`).
        inout channelB; // Bidirectional physical wire interface for FlexRay Channel B (active when `hasChannelB` is `true`).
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
