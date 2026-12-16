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
    parameters:
        @display("bgb=560,300");
        @figure[sky](type=rectangle; pos=0,0; size=560,68; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,68; size=560,122; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,190; size=560,110; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,68,560,68; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[surfaceLabel](type=text; pos=14,74; text="Sea surface"; color=#103550; zIndex=-1);
    submodules:
        radioMedium: AcousticRadioMedium {
            @display("p=280,34;is=s");
        }
        sourcePosition: StationaryMobility {
            updateDisplayString = false;
            @display("p=165,258;is=s");
        }
        receiverPosition: StationaryMobility {
            updateDisplayString = false;
            @display("p=395,258;is=s");
        }
        source: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
            @display("p=165,180;i=maritime/sensor");
        }
        receiver: GenericRadio {
            antenna.mobilityModule = "^.^.receiverPosition";
            @display("p=395,120;i=maritime/buoy");
        }
        generator: ActivePacketSource {
            @display("p=68,180;is=s");
        }
        sink: PassivePacketSink {
            @display("p=492,120;is=s");
        }
    connections allowunconnected:
        generator.out --> source.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
