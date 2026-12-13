// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acoustic;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

// Drives an acoustic radio pair directly to compare analytical propagation and reception
// settings without network routing.
//
network AcousticComparison
{
    submodules:
        radioMedium: AcousticRadioMedium;
        sourcePosition: StationaryMobility;
        receiverPosition: StationaryMobility;
        source: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
            @display("i=maritime/sensor");
        }
        receiver: GenericRadio {
            antenna.mobilityModule = "^.^.receiverPosition";
            @display("i=maritime/buoy");
        }
        generator: ActivePacketSource;
        sink: PassivePacketSink;
    connections allowunconnected:
        generator.out --> source.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
