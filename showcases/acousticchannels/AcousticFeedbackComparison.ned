// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticchannels;

import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.acousticthreshold.AcousticFeedbackSource;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.sink.PassivePacketSink;

network AcousticFeedbackComparison extends AcousticChannelComparison
{
    submodules:
        feedbackMedium: AcousticRadioMedium {
            @display("p=320,75;is=s");
        }
        feedbackSource: AcousticFeedbackSource {
            dataReceiver = "^.receiver";
            dataTransmitter = "^.transmitter";
            returnTransmitter = "^.returnTransmitter";
            @display("p=570,205");
        }
        returnTransmitter: GenericRadio {
            antenna.mobilityModule = "^.^.buoyPosition";
            radioMediumModule = "feedbackMedium";
            @display("p=455,210");
        }
        returnReceiver: GenericRadio {
            antenna.mobilityModule = "^.^.sourcePosition";
            radioMediumModule = "feedbackMedium";
            @display("p=165,220");
        }
        feedbackSink: PassivePacketSink {
            @display("p=65,220");
        }
    connections allowunconnected:
        feedbackSource.out --> returnTransmitter.upperLayerIn;
        returnReceiver.upperLayerOut --> feedbackSink.in;
}
