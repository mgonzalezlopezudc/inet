// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.validation.acoustic;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.acousticper.AcousticPerMedium;
import inet.physicallayer.wireless.acousticper.AcousticPerRadio;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

network AcousticPerValidation
{
    submodules:
        radioMedium: AcousticPerMedium;
        sourcePosition: StationaryMobility;
        receiverPosition: StationaryMobility;
        source: AcousticPerRadio { antenna.mobilityModule = "^.^.sourcePosition"; }
        receiver: AcousticPerRadio { antenna.mobilityModule = "^.^.receiverPosition"; }
        generator: ActivePacketSource;
        sink: PassivePacketSink;
    connections allowunconnected:
        generator.out --> source.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
