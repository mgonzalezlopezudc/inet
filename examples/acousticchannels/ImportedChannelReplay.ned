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
        @figure[sky](type=rectangle; pos=0,0; size=640,76; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,76; size=640,124; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,200; size=640,100; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,76,640,76; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[surfaceLabel](type=text; pos=14,82; text="Imported underwater acoustic channel"; color=#103550; zIndex=-1);
    submodules:
        radioMedium: <default("ImportedAcousticRadioMedium")> like IRadioMedium {
            @display("p=320,38;is=s");
        }
        source: ActivePacketSource {
            @display("p=68,180;is=s");
        }
        sink: PassivePacketSink {
            @display("p=572,140;is=s");
        }
        sourcePosition: StationaryMobility {
            updateDisplayString = false;
            @display("p=165,256;is=s");
        }
        buoyPosition: StationaryMobility {
            updateDisplayString = false;
            @display("p=455,256;is=s");
        }
        thirdPosition: StationaryMobility {
            updateDisplayString = false;
            @display("p=320,256;is=s");
        }
        transmitter: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
            @display("p=165,180;i=maritime/sensor");
        }
        receiver: GenericRadio {
            antenna.mobilityModule = "^.^.buoyPosition";
            @display("p=455,140;i=maritime/buoy");
        }
        thirdRadio: GenericRadio {
            antenna.mobilityModule = "^.^.thirdPosition";
            @display("p=320,175;i=maritime/relay");
        }
    connections allowunconnected:
        source.out --> transmitter.upperLayerIn;
        receiver.upperLayerOut --> sink.in;
}
