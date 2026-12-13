// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acousticchannels;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.acousticimport.ImportedAcousticRadioMedium;
import inet.physicallayer.wireless.common.contract.packetlevel.IRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

// Replays imported acoustic paths between stationary radios. The third radio lets the
// scenario exercise another endpoint on the same medium.
//
network ImportedChannelReplay
{
    parameters:
        @display("bgb=640,300");
    submodules:
        radioMedium: <default("ImportedAcousticRadioMedium")> like IRadioMedium {
            @display("p=320,75");
        }
        source: ActivePacketSource {
            @display("p=70,170");
        }
        sink: PassivePacketSink {
            @display("p=570,170");
        }
        sourcePosition: StationaryMobility {
            @display("p=160,245");
        }
        buoyPosition: StationaryMobility {
            @display("p=445,245");
        }
        thirdPosition: StationaryMobility {
            @display("p=320,245");
        }
        transmitter: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
            @display("p=160,170;i=maritime/sensor");
        }
        receiver: GenericRadio {
            antenna.mobilityModule = "^.^.buoyPosition";
            @display("p=445,170;i=maritime/buoy");
        }
        thirdRadio: GenericRadio {
            antenna.mobilityModule = "^.^.thirdPosition";
            @display("p=320,170");
        }
    connections allowunconnected:
        source.out --> transmitter.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
