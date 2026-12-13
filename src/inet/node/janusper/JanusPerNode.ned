// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.janusper;

import inet.applications.janus.JanusApplication;
import inet.linklayer.janus.JanusMac;
import inet.mobility.contract.IMobility;
import inet.physicallayer.wireless.janusper.JanusPerRadio;
import inet.queueing.queue.PacketQueue;

// Half-duplex baseline JANUS node for a dedicated AcousticPerMedium.
module JanusPerNode
{
    parameters:
        string radioMediumModule = default("radioMedium"); // Path to the shared medium as resolved by the radio.
        @networkNode;
        @display("i=misc/sensor");
    submodules:
        mobility: <default("StationaryMobility")> like IMobility;
        app: JanusApplication;
        queue: PacketQueue {
            parameters:
                packetCapacity = -1;
                dataCapacity = -1b;
        }
        mac: JanusMac;
        radio: JanusPerRadio {
            parameters:
                radioMediumModule = parent.radioMediumModule;
                antenna.mobilityModule = "^.^.mobility";
        }
    connections allowunconnected:
        app.out --> queue.in;
        queue.out --> mac.packetIn;
        mac.packetOut --> app.in;
        mac.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> mac.radioIn;
}
