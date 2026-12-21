// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustictone;

// Observes a dedicated contention band and returns a binary result for each tone round.
// The data radio can mask measurements during local transmission. Connect the result to
// the tone access MAC.
//
simple AcousticToneObserver
{
    parameters:
        string radioModule; // Path to the radio used for channel observations.
        string dataRadioModule; // Path to the data radio whose transmissions can mask tone detection.
        string resultModule; // Optional module receiving round results through its toneIn gate.
        int pilotCount = default(0); // Number of orthogonal frequency pilot bins (0 selects legacy binary detection).
        int localPilotIndex = default(-1); // Local station pilot bin index in [0, pilotCount) when pilotCount > 0.
        double pilotBaseFrequency @unit(Hz) = default(10000Hz); // Center frequency of pilot bin 0.
        double pilotSpacing @unit(Hz) = default(400Hz); // Frequency spacing between adjacent pilot bins.
        double pilotBandwidth @unit(Hz) = default(200Hz); // Listening bandwidth per pilot bin.
        @class(AcousticToneObserver);
        @display("i=maritime/tone_detector");
    gates:
        input roundIn; // Start a tone contention round.
        output roundOut; // Report the outcome of tone contention.
        input radioIn; // Incoming packets from the radio.
        output radioOut; // Packets submitted for radio transmission.
}
