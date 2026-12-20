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
        int pilotCount = default(0); // Number of orthogonal frequency pilot bins (0 selects legacy binary detection).
        int localPilotIndex = default(-1); // Local station pilot bin index in [0, pilotCount) when pilotCount > 0.
        double pilotBaseFrequency @unit(Hz) = default(10000Hz); // Center frequency of pilot bin 0.
        double pilotSpacing @unit(Hz) = default(400Hz); // Frequency spacing between adjacent pilot bins.
        double pilotBandwidth @unit(Hz) = default(200Hz); // Bandwidth of each pilot bin.
        @display("bgb=320,300;i=block/wrxtx");
    gates:
        input roundIn @directIn; // Start a tone contention round.
        output roundOut; // Report the outcome of tone contention.
    submodules:
        observer: AcousticToneObserver {
            radioModule = "^.radio";
            dataRadioModule = parent.dataRadioModule;
            resultModule = parent.resultModule;
            pilotCount = parent.pilotCount;
            localPilotIndex = parent.localPilotIndex;
            pilotBaseFrequency = parent.pilotBaseFrequency;
            pilotSpacing = parent.pilotSpacing;
            pilotBandwidth = parent.pilotBandwidth;
            @display("p=160,90;i=block/control");
        }
        radio: GenericRadio {
            antenna.mobilityModule = parent.mobilityModule;
            radioMediumModule = parent.radioMediumModule;
            energySourceModule = parent.energySourceModule;
            signalAnalogRepresentation = "dimensional";
            initialRadioMode = "transceiver";
            receiver.typename = "AcousticReceiver";
            receiver.analogModel.defaultCenterFrequency = parent.pilotCount > 0 ? parent.pilotBaseFrequency + parent.localPilotIndex * parent.pilotSpacing : parent.toneFrequency;
            receiver.analogModel.defaultBandwidth = parent.pilotCount > 0 ? parent.pilotBandwidth : parent.toneBandwidth;
            receiver.analogModel.defaultSensitivity = 30dBm;
            receiver.energyDetection = parent.energyDetection;
            transmitter.analogModel.centerFrequency = parent.pilotCount > 0 ? parent.pilotBaseFrequency + parent.localPilotIndex * parent.pilotSpacing : parent.toneFrequency;
            transmitter.analogModel.bandwidth = parent.pilotCount > 0 ? parent.pilotBandwidth : parent.toneBandwidth;
            transmitter.analogModel.power = parent.tonePower;
            transmitter.headerLength = 96b;
            transmitter.bitrate = 19200bps;
            transmitter.preambleDuration = 0s;
            @display("p=160,210;i=block/wrxtx");
        }
    connections allowunconnected:
        roundIn --> observer.roundIn;
        observer.roundOut --> roundOut;
        observer.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> observer.radioIn;
}
