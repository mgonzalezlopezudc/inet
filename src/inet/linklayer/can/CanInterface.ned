//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can;

import inet.linklayer.can.contract.ICanInterface;
import inet.linklayer.can.contract.ICanMac;
import inet.networklayer.common.NetworkInterface;
import inet.physicallayer.wired.can.ICanPhy;
import inet.queueing.contract.IPacketQueue;
import inet.queueing.contract.ITrafficConditioner;

//
// CAN network interface composing optional traffic conditioners, a CAN-ID
// priority PacketQueue, CanMac, and CanPhy.
//
module CanInterface extends NetworkInterface like ICanInterface
{
    parameters:
        string interfaceTableModule;
        string protocol = default("can");
        double bitrate @unit(bps) = default(500kbps);
        *.interfaceTableModule = default(absPath(this.interfaceTableModule));
        mac.bitrate = default(this.bitrate);
        phy.nominalBitrate = default(this.bitrate);
    gates:
        input upperLayerIn;
        output upperLayerOut;
        inout phys;
    submodules:
        egressTC: <default("")> like ITrafficConditioner if typename != "" {
            @display("p=300,100");
        }
        ingressTC: <default("")> like ITrafficConditioner if typename != "" {
            @display("p=700,100");
        }
        queue: <default("PacketQueue")> like IPacketQueue {
            parameters:
                comparatorClass = default("inet::can::CanIdPacketComparator");
                packetCapacity = default(1000);
                @display("p=300,250");
        }
        mac: <default("CanMac")> like ICanMac {
            @display("p=500,350");
        }
        phy: <default("CanPhy")> like ICanPhy {
            @display("p=500,500");
        }
    connections:
        upperLayerIn --> { @display("m=n"); } --> egressTC.in if exists(egressTC);
        egressTC.out --> queue.in if exists(egressTC);
        upperLayerIn --> { @display("m=n"); } --> queue.in if !exists(egressTC);

        queue.out --> mac.upperLayerIn;
        mac.lowerLayerOut --> phy.upperLayerIn;
        phy.upperLayerOut --> mac.lowerLayerIn;
        phy.phys <--> { @display("m=s"); } <--> phys;

        mac.upperLayerOut --> ingressTC.in if exists(ingressTC);
        ingressTC.out --> { @display("m=n"); } --> upperLayerOut if exists(ingressTC);
        mac.upperLayerOut --> { @display("m=n"); } --> upperLayerOut if !exists(ingressTC);
}
