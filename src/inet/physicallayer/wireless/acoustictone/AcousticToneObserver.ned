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
        @class(AcousticToneObserver);
    gates:
        input roundIn; // Start a tone contention round.
        output roundOut; // Report the outcome of tone contention.
        input radioIn; // Incoming packets from the radio.
        output radioOut; // Packets submitted for radio transmission.
}
