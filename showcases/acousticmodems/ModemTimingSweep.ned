// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticmodems;

import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.acousticmodemtiming.FixedModemTimingTx;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.filter.ContentBasedFilter;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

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
            @statistic[serviceAttempts](source=transmissionStarted; record=count);
            @display("p=183,110");
        }
        receiver: GenericRadio {
            antenna.mobilityModule = "^.^.receiverPosition";
            receiver.typename = "AcousticReceiver";
            initialRadioMode = "receiver";
            @display("p=420,110");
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
