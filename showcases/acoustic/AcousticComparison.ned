// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acoustic;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

network AcousticComparison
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
