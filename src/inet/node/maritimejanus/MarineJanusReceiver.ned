// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.maritimejanus;

import inet.applications.maritimejanus.MarineJanusEventMapper;
import inet.linklayer.janus.JanusMac;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.janus.JanusRadio;
import inet.queueing.queue.PacketQueue;

// A stationary JANUS receiver with a dedicated application packet consumer.
module MarineJanusReceiver
{
    parameters:
        string radioMediumModule = default("radioMedium"); // Path to the shared medium as resolved by the radio.
        string forwarderModule; // Relative to the mapper submodule.
        int sourceId; // Source identifier carried in the observation header.
        @networkNode;
        @display("bgb=540,470;i=maritime/sensor");
        @figure[applicationLayer](type=rectangle; pos=190,15; size=330,130; lineColor=#808080; cornerRadius=5; fillColor=#ffff00; fillOpacity=0.08);
        @figure[applicationLayer.title](type=text; pos=515,20; anchor=ne; text="application layer");
        @figure[linkLayer](type=rectangle; pos=190,165; size=330,130; lineColor=#808080; cornerRadius=5; fillColor=#0080ff; fillOpacity=0.08);
        @figure[linkLayer.title](type=text; pos=515,170; anchor=ne; text="link layer");
        @figure[physicalLayer](type=rectangle; pos=190,315; size=330,135; lineColor=#808080; cornerRadius=5; fillColor=#00ff00; fillOpacity=0.08);
        @figure[physicalLayer.title](type=text; pos=515,320; anchor=ne; text="physical layer");
    submodules:
        mobility: StationaryMobility {
            @display("p=95,100;is=s");
        }
        mapper: MarineJanusEventMapper {
            parameters:
                sourceId = parent.sourceId;
                forwarderModule = parent.forwarderModule;
                @display("p=355,85");
        }
        queue: PacketQueue {
            parameters:
                packetCapacity = 1;
                @display("p=275,235;q=l2queue");
        }
        mac: JanusMac {
            @display("p=415,235");
        }
        radio: JanusRadio {
            parameters:
                radioMediumModule = parent.radioMediumModule;
                antenna.mobilityModule = "^.^.mobility";
                @display("p=415,385");
        }
    connections allowunconnected:
        queue.out --> mac.packetIn;
        mac.packetOut --> mapper.packetIn;
        mac.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> mac.radioIn;
}
