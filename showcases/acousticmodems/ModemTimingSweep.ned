// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticmodems;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.acousticmodemtiming.FixedAcousticModemRadio;
import inet.physicallayer.wireless.acousticmodemtiming.FixedModemTimingTx;
import inet.queueing.filter.ContentBasedFilter;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

// Measures reception over a direct acoustic path while changing modem timing and link
// parameters.
//
network ModemTimingSweep
{
    parameters:
        @display("bgb=640,240");
        @figure[sky](type=rectangle; pos=0,0; size=640,68; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,68; size=640,102; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,170; size=640,70; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,68,640,68; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        radioMedium: AcousticRadioMedium {
            @display("p=320,34;is=s");
        }
        sourcePosition: StationaryMobility {
            updateDisplayString = false;
            @display("p=183,205;is=s");
        }
        receiverPosition: StationaryMobility {
            updateDisplayString = false;
            @display("p=420,205;is=s");
        }
        source: ActivePacketSource {
            @display("p=63,128;is=s");
        }
        service: FixedModemTimingTx {
            mobilityModule = "^.^.^.sourcePosition";
            @statistic[serviceAttempts](source=transmissionStarted; record=count); // Number of modem transmissions started, including unsuccessful receptions.
            @display("p=183,128;i=maritime/sensor");
        }
        receiver: FixedAcousticModemRadio {
            antenna.mobilityModule = "^.^.receiverPosition";
            initialRadioMode = "receiver";
            @display("p=420,128;i=maritime/buoy");
        }
        validReception: ContentBasedFilter {
            packetFilter = expr(!hasBitError);
            @display("p=505,128;is=s");
        }
        sink: PassivePacketSink {
            @display("p=590,128;is=s");
        }
    connections allowunconnected:
        source.out --> service.in;
        receiver.upperLayerOut --> validReception.in;
        validReception.out --> sink.in;
}
