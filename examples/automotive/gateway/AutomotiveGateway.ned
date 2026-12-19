//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.gateway;

import inet.applications.automotive.gateway.CanGateway;
import inet.applications.automotive.gateway.AutomotiveEcu;
import inet.applications.automotive.gateway.GatewayPayloadVerifier;
import inet.applications.ethernet.EthernetSocketIo;
import inet.clock.model.OscillatorBasedClock;
import inet.clock.oscillator.ConstantDriftOscillator;
import inet.common.MessageDispatcher;
import inet.linklayer.can.CanInterface;
import inet.linklayer.ethernet.basic.EthernetInterface;
import inet.linklayer.ethernet.basic.EthernetEncapsulation;
import inet.linklayer.flexray.FlexRayClusterConfiguration;
import inet.linklayer.flexray.FlexRayInterface;
import inet.networklayer.common.InterfaceTable;
import inet.node.base.NodeBase;
import inet.node.can.CanNode;
import inet.node.flexray.FlexRayNode;
import inet.physicallayer.wired.can.CanBus;
import inet.physicallayer.wired.common.WireJunction;
import inet.physicallayer.wired.flexray.FlexRayWire;
import inet.physicallayer.wired.flexray.FlexRayActiveStar;

module GatewayNode extends NodeBase
{
    parameters:
        string configurationModule;
        string configurationPath = absPath(configurationModule);
        string nodeName = default(fullName());
        bool hasChannelA = default(true);
        bool hasChannelB = default(false);
        bool hasProcessor = default(false); // Insert a schedulable ECU before CAN forwarding
        bool initiallyAwake = default(true);
        clock.typename = "OscillatorBasedClock";
        clock.oscillator.typename = "ConstantDriftOscillator";
        clock.oscillator.nominalTickLength = 25ns;
        *.interfaceTableModule = default(absPath(".interfaceTable"));
    gates:
        inout canBus;
        inout channelA;
        inout channelB;
        inout ethernet;
    submodules:
        interfaceTable: InterfaceTable;
        host: CanGateway;
        ecu: AutomotiveEcu if hasProcessor {
            @display("i=automotive/realistic/ecu");
        }
        canDispatcher: MessageDispatcher;
        flexDispatcher: MessageDispatcher;
        ethernetDispatcher: MessageDispatcher;
        can: CanInterface;
        flexray: FlexRayInterface {
            configurationModule = parent.configurationPath;
            nodeName = parent.nodeName;
            clockModule = absPath("^.clock");
            hasChannelA = true;
            hasChannelB = parent.hasChannelB;
            initiallyAwake = parent.initiallyAwake;
        }
        ethernetSocket: EthernetSocketIo {
            interface = "eth";
            remoteAddress = "FF:FF:FF:FF:FF:FF";
        }
        encapsulation: EthernetEncapsulation { registerProtocol = true; }
        eth: EthernetInterface;
    connections allowunconnected:
        host.canOut --> canDispatcher.in++;
        canDispatcher.out++ --> host.canIn;
        canDispatcher.out++ --> can.upperLayerIn;
        can.upperLayerOut --> canDispatcher.in++ if !hasProcessor;
        can.upperLayerOut --> ecu.in if hasProcessor;
        ecu.out --> canDispatcher.in++ if hasProcessor;
        canBus <--> can.phys;
        host.flexrayOut --> flexDispatcher.in++;
        flexDispatcher.out++ --> host.flexrayIn;
        flexDispatcher.out++ --> flexray.hostIn;
        flexray.hostOut --> flexDispatcher.in++;
        channelA <--> flexray.channelA;
        channelB <--> flexray.channelB if hasChannelB;
        host.ethernetOut --> ethernetSocket.trafficIn;
        ethernetSocket.socketOut --> ethernetDispatcher.in++;
        ethernetDispatcher.out++ --> ethernetSocket.socketIn;
        ethernetDispatcher.out++ --> encapsulation.upperLayerIn;
        encapsulation.upperLayerOut --> ethernetDispatcher.in++;
        encapsulation.lowerLayerOut --> eth.upperLayerIn;
        eth.upperLayerOut --> encapsulation.lowerLayerIn;
        ethernet <--> eth.phys;
}

module GatewayEthernetReceiver extends NodeBase
{
    parameters:
        *.interfaceTableModule = default(absPath(".interfaceTable"));
    gates:
        inout ethernet;
    submodules:
        interfaceTable: InterfaceTable;
        dispatcher: MessageDispatcher;
        socket: EthernetSocketIo {
            interface = "eth";
            localAddress = "FF:FF:FF:FF:FF:FF";
            protocol = "automotiveGatewayPayload";
            steal = true;
        }
        sink: GatewayPayloadVerifier;
        encapsulation: EthernetEncapsulation { registerProtocol = true; }
        eth: EthernetInterface;
    connections allowunconnected:
        socket.trafficOut --> sink.in;
        socket.socketOut --> dispatcher.in++;
        dispatcher.out++ --> socket.socketIn;
        dispatcher.out++ --> encapsulation.upperLayerIn;
        encapsulation.upperLayerOut --> dispatcher.in++;
        encapsulation.lowerLayerOut --> eth.upperLayerIn;
        eth.upperLayerOut --> encapsulation.lowerLayerIn;
        ethernet <--> eth.phys;
}

module GatewayScenario
{
    parameters:
        bool dualChannel = default(false); // Use two independently switchable active stars
        bool hasBackgroundTraffic = default(false);
    submodules:
        configuration: FlexRayClusterConfiguration;
        bus: CanBus;
        source: CanNode;
        background: CanNode if hasBackgroundTraffic;
        gateway: GatewayNode {
            @display("i=automotive/realistic/gateway");
            configurationModule = "^.configuration";
            hasChannelB = parent.dualChannel;
        }
        peer[2]: FlexRayNode {
            configurationModule = "^.configuration";
            hasChannelB = parent.dualChannel;
            host.typename = default("inet.applications.flexray.FlexRayDemoApp");
        }
        tap[3]: WireJunction if !dualChannel;
        starA: FlexRayActiveStar if dualChannel;
        starB: FlexRayActiveStar if dualChannel;
        receiver: GatewayEthernetReceiver {
            @display("i=automotive/realistic/monitor");
        }
    connections allowunconnected:
        source.cang[0] <--> bus.port++;
        background.cang[0] <--> bus.port++ if hasBackgroundTraffic;
        gateway.canBus <--> bus.port++;
        gateway.channelA <--> FlexRayWire <--> tap[0].port++ if !dualChannel;
        gateway.channelA <--> FlexRayWire { delay = 75ns; } <--> starA.branch++ if dualChannel;
        gateway.channelB <--> FlexRayWire { delay = 75ns; } <--> starB.branch++ if dualChannel;
        for i=0..1 {
            peer[i].channelA <--> FlexRayWire <--> tap[i+1].port++ if !dualChannel;
            tap[i].port++ <--> FlexRayWire { delay = 125ns; } <--> tap[i+1].port++ if !dualChannel;
            peer[i].channelA <--> FlexRayWire { delay = 75ns; } <--> starA.branch++ if dualChannel;
            peer[i].channelB <--> FlexRayWire { delay = 75ns; } <--> starB.branch++ if dualChannel;
        }
        gateway.ethernet <--> { datarate = 100Mbps; delay = 1us; } <--> receiver.ethernet;
}

network AutomotiveGateway extends GatewayScenario
{
}
