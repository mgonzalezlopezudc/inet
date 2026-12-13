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
        @display("bgb=640,205");
    submodules:
        radioMedium: AcousticRadioMedium {
            @display("p=325,52");
        }
        sourcePosition: StationaryMobility {
            @display("p=183,163");
        }
        receiverPosition: StationaryMobility {
            @display("p=420,163");
        }
        source: ActivePacketSource {
            @display("p=63,110");
        }
        service: FixedModemTimingTx {
            mobilityModule = "^.^.^.sourcePosition";
            @statistic[serviceAttempts](source=transmissionStarted; record=count); // Number of modem transmissions started, including unsuccessful receptions.
            @display("p=183,110;i=maritime/sensor");
        }
        receiver: FixedAcousticModemRadio {
            antenna.mobilityModule = "^.^.receiverPosition";
            initialRadioMode = "receiver";
            @display("p=420,110;i=maritime/buoy");
        }
        validReception: ContentBasedFilter {
            packetFilter = expr(!hasBitError);
            @display("p=502,110");
        }
        sink: PassivePacketSink {
            @display("p=590,110");
        }
    connections allowunconnected:
        source.out --> service.in;
        receiver.upperLayerOut --> validReception.in;
        validReception.out --> sink.in;
}
