// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustictlohi;

import inet.linklayer.acoustic.AcousticSlottedAlohaMac;

// Synchronized research access using a binary tone detector and bounded random backoff.
// The guard covers the 105 ms contention phase and at least 100 ms of propagation.
module AcousticToneAccessMac extends AcousticSlottedAlohaMac
{
    parameters:
        string tonePortModule = default("^.tone"); // Path to the dedicated tone port for contention rounds.
        probability = 1;
        @class(AcousticToneAccessMac);
        @signal[toneOutcome](type=int); // Result code for the completed tone contention round.
        @signal[detectedContenders](type=int); // Number of distinct remote pilot contenders detected in the round (0 in legacy binary mode).
        @signal[backoffSlots](type=int); // Number of slots selected for the next contention delay.
        @statistic[toneOutcome](record=vector); // Result code for the completed tone contention round.
        @statistic[detectedContenders](record=vector); // Number of distinct remote pilot contenders detected in the round.
        @statistic[backoffSlots](record=vector); // Number of slots selected for the next contention delay.
        @display("i=maritime/acoustic_mac");

    gates:
        input toneIn @directIn; // Receive contention results from the dedicated tone observer.
}
