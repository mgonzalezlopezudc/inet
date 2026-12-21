// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.janus;

import inet.applications.janus.JanusApplication;
import inet.linklayer.janus.JanusMac;
import inet.mobility.contract.IMobility;
import inet.physicallayer.wireless.common.contract.packetlevel.IRadio;
import inet.queueing.contract.IPacketQueue;

// Half-duplex JANUS node with an unbounded FIFO by default. A replacement radio
// must support JANUS framing, bandwidth-based timing and immediate mode changes.
// The application pushes packets without checking for backpressure.
module JanusNode
{
    parameters:
        string radioMediumModule = default("radioMedium"); // Path to the shared medium as resolved by the radio.
        @networkNode;
        @display("bgb=540,470;i=maritime/acoustic_modem");
        @figure[applicationLayer](type=rectangle; pos=190,15; size=330,130; lineColor=#808080; cornerRadius=5; fillColor=#ffff00; fillOpacity=0.08);
        @figure[applicationLayer.title](type=text; pos=515,20; anchor=ne; text="application layer");
        @figure[linkLayer](type=rectangle; pos=190,165; size=330,130; lineColor=#808080; cornerRadius=5; fillColor=#0080ff; fillOpacity=0.08);
        @figure[linkLayer.title](type=text; pos=515,170; anchor=ne; text="link layer");
        @figure[physicalLayer](type=rectangle; pos=190,315; size=330,135; lineColor=#808080; cornerRadius=5; fillColor=#00ff00; fillOpacity=0.08);
        @figure[physicalLayer.title](type=text; pos=515,320; anchor=ne; text="physical layer");
    submodules:
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=95,100;is=s");
        }
        app: JanusApplication {
            @display("p=355,85");
        }
        queue: <default("PacketQueue")> like IPacketQueue {
            parameters:
                @display("p=275,235;q=l2queue");
        }
        mac: JanusMac {
            @display("p=415,235");
        }
        radio: <default("JanusRadio")> like IRadio {
            parameters:
                radioMediumModule = parent.radioMediumModule;
                antenna.mobilityModule = "^.^.mobility";
                @display("p=415,385");
        }
    connections allowunconnected:
        app.out --> queue.in;
        queue.out --> mac.packetIn;
        mac.packetOut --> app.in;
        mac.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> mac.radioIn;
}
