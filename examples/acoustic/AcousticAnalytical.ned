// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acoustic;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

// Two generic radios exercise the analytical acoustic medium directly.
network AcousticAnalytical
{
    submodules:
        radioMedium: AcousticRadioMedium;
        sourcePosition: StationaryMobility;
        receiverPosition: StationaryMobility;
        source: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
        }
        receiver: GenericRadio {
            antenna.mobilityModule = "^.^.receiverPosition";
        }
        generator: ActivePacketSource;
        sink: PassivePacketSink;
    connections allowunconnected:
        generator.out --> source.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
