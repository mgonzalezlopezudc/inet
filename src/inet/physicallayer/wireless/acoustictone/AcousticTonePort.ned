// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustictone;

import inet.physicallayer.wireless.generic.GenericRadio;

// A dedicated tone radio and local round observer.
// Configure its band outside the data radio's listening band.
module AcousticTonePort
{
    parameters:
        string mobilityModule; // Path to the mobility model providing position and orientation.
        string radioMediumModule; // Path to the shared medium as resolved by the radio.
        string energySourceModule = default(""); // Path to the node's energy source for power accounting.
        string dataRadioModule = default(""); // From the observer, when own data transmission masks a sample.
        string resultModule = default(""); // From the observer, optional direct recipient with a toneIn gate.
        double toneFrequency @unit(Hz) = default(11520Hz); // Center frequency of the dedicated contention band.
        double toneBandwidth @unit(Hz) = default(4160Hz); // Width of the contention band. Keep it separate from the data band.
        double tonePower @unit(W) = default(1uW); // Transmit power of the contention tone.
        double energyDetection @unit(dBm) = default(-110dBm); // Received power threshold for declaring the listening band busy.
    gates:
        input roundIn @directIn; // Start a tone contention round.
        output roundOut; // Report the outcome of tone contention.
    submodules:
        observer: AcousticToneObserver {
            radioModule = "^.radio";
            dataRadioModule = parent.dataRadioModule;
            resultModule = parent.resultModule;
        }
        radio: GenericRadio {
            antenna.mobilityModule = parent.mobilityModule;
            radioMediumModule = parent.radioMediumModule;
            energySourceModule = parent.energySourceModule;
            signalAnalogRepresentation = "dimensional";
            initialRadioMode = "transceiver";
            receiver.typename = "AcousticReceiver";
            receiver.analogModel.defaultCenterFrequency = parent.toneFrequency;
            receiver.analogModel.defaultBandwidth = parent.toneBandwidth;
            receiver.analogModel.defaultSensitivity = 30dBm;
            receiver.energyDetection = parent.energyDetection;
            transmitter.analogModel.centerFrequency = parent.toneFrequency;
            transmitter.analogModel.bandwidth = parent.toneBandwidth;
            transmitter.analogModel.power = parent.tonePower;
            transmitter.headerLength = 96b;
            transmitter.bitrate = 19200bps;
            transmitter.preambleDuration = 0s;
        }
    connections allowunconnected:
        roundIn --> observer.roundIn;
        observer.roundOut --> roundOut;
        observer.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> observer.radioIn;
}
