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
        @display("i=misc/sensor");
    submodules:
        mobility: StationaryMobility;
        mapper: MarineJanusEventMapper {
            parameters:
                sourceId = parent.sourceId;
                forwarderModule = parent.forwarderModule;
        }
        queue: PacketQueue {
            parameters:
                packetCapacity = 1;
        }
        mac: JanusMac;
        radio: JanusRadio {
            parameters:
                radioMediumModule = parent.radioMediumModule;
                antenna.mobilityModule = "^.^.mobility";
        }
    connections allowunconnected:
        queue.out --> mac.packetIn;
        mac.packetOut --> mapper.packetIn;
        mac.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> mac.radioIn;
}
