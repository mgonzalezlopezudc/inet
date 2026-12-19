//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.platform;

import inet.applications.automotive.gateway.AutomotiveEcu;
import inet.applications.automotive.vehicle.BrakeCommandSink;
import inet.applications.automotive.vehicle.LinTelemetry;
import inet.applications.automotive.vehicle.VehicleCommandAdapter;
import inet.applications.ethernet.EthernetSocketIo;
import inet.common.MessageDispatcher;
import inet.examples.automotive.connected.ConnectedVehicle;
import inet.examples.automotive.lin.LinBodyNetwork;
import inet.linklayer.can.CanInterface;
import inet.linklayer.ethernet.basic.EthernetEncapsulation;
import inet.linklayer.ethernet.basic.EthernetInterface;
import inet.networklayer.common.InterfaceTable;
import inet.node.base.NodeBase;
import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;
import inet.queueing.common.PacketMultiplexer;

module BrakeCanReceiver extends NodeBase
{
    parameters:
        *.interfaceTableModule = default(absPath(".interfaceTable"));
    gates:
        inout canBus;
        output out;
    submodules:
        interfaceTable: InterfaceTable;
        can: CanInterface {
            mac.acceptanceFilter = default("0x100/0x7FF");
        }
    connections allowunconnected:
        canBus <--> can.phys;
        can.upperLayerOut --> out;
}

// Each direction has its own interface, queue and physical transmission.
module ZonePort extends NodeBase
{
    parameters:
        bool transmit;
        *.interfaceTableModule = default(absPath(".interfaceTable"));
    gates:
        input in @loose;
        output out @loose;
        inout ethernet;
    submodules:
        interfaceTable: InterfaceTable;
        socket: EthernetSocketIo {
            interface = "eth";
            localAddress = parent.transmit ? "" : "FF:FF:FF:FF:FF:FF";
            remoteAddress = parent.transmit ? "FF:FF:FF:FF:FF:FF" : "";
            protocol = parent.transmit ? "" : "automotiveGatewayPayload";
            steal = !parent.transmit;
        }
        dispatcher: MessageDispatcher;
        encapsulation: EthernetEncapsulation { registerProtocol = true; }
        eth: EthernetInterface;
    connections allowunconnected:
        in --> socket.trafficIn if transmit;
        socket.trafficOut --> out if !transmit;
        socket.socketOut --> dispatcher.in++;
        dispatcher.out++ --> socket.socketIn;
        dispatcher.out++ --> encapsulation.upperLayerIn;
        encapsulation.upperLayerOut --> dispatcher.in++;
        encapsulation.lowerLayerOut --> eth.upperLayerIn;
        eth.upperLayerOut --> encapsulation.lowerLayerIn;
        eth.phys <--> ethernet;
}

module ZoneLink
{
    parameters:
        bool failed = default(false);
    gates:
        input in;
        output out;
    submodules:
        tx: ZonePort { transmit = true; }
        rx: ZonePort { transmit = false; }
    connections:
        in --> tx.in;
        tx.ethernet <--> { datarate = 100Mbps; delay = 1us; disabled = parent.failed; } <--> rx.ethernet;
        rx.out --> out;
}

module BodyClusters
{
    submodules:
        cluster[2]: LinBodyNetwork;
}

network VehiclePlatform extends ConnectedVehicle
{
    parameters:
        bool zonal = default(false);
        bool hasBackgroundTraffic = default(false);
        bool bodyTraffic = default(false);
        bool replicated = default(false);
        int numPaths = replicated ? 2 : 1;
    submodules:
        bus: CanBus if !detailed;
        source: CanNode if !detailed;
        background: CanNode if !detailed && hasBackgroundTraffic;
        receiver: BrakeCanReceiver if !detailed;
        inputStage: VehicleCommandAdapter if !detailed;
        ecu: AutomotiveEcu if !detailed;
        sink: BrakeCommandSink if !detailed {
            transport = parent.zonal ? "Ethernet" : "CAN";
            mobilityModule = "^.rear.mobility";
        }
        uplink: ZoneLink if zonal;
        outputStage: VehicleCommandAdapter if zonal { canInput = false; }
        downlink[numPaths]: ZoneLink if zonal;
        combine: PacketMultiplexer if zonal;
        body: BodyClusters if bodyTraffic;
        telemetry[2]: LinTelemetry if bodyTraffic && zonal {
            sourceModule = "^.body.cluster[" + string(index) + "].master";
        }
        bodyLink[2]: ZoneLink if bodyTraffic && zonal;
        bodyInputs: PacketMultiplexer if bodyTraffic && zonal;
    connections allowunconnected:
        source.cang[0] <--> bus.port++ if !detailed;
        background.cang[0] <--> bus.port++ if !detailed && hasBackgroundTraffic;
        receiver.canBus <--> bus.port++ if !detailed;
        receiver.out --> inputStage.in if !detailed;
        inputStage.out++ --> ecu.in if !detailed && !zonal;
        ecu.out --> sink.in if !detailed && !zonal;
        inputStage.out++ --> uplink.in if zonal;
        uplink.out --> ecu.in if zonal;
        ecu.out --> outputStage.in if zonal;
        for i=0..numPaths-1 {
            outputStage.out++ --> downlink[i].in if zonal;
            downlink[i].out --> combine.in++ if zonal;
        }
        combine.out --> sink.in if zonal;
        for i=0..1 {
            telemetry[i].out --> bodyLink[i].in if bodyTraffic && zonal;
            bodyLink[i].out --> bodyInputs.in++ if bodyTraffic && zonal;
        }
        bodyInputs.out --> ecu.backgroundIn if bodyTraffic && zonal;
}
