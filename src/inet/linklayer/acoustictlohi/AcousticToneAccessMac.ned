// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustictlohi;

import inet.linklayer.acoustic.AcousticSlottedAlohaMac;

// Synchronized research access using a binary tone detector and bounded random backoff.
// The guard covers the 105 ms contention phase and at least 100 ms of propagation.
module AcousticToneAccessMac extends AcousticSlottedAlohaMac
{
    parameters:
        string tonePortModule = default("^.tone");
        probability = 1;
        @class(AcousticToneAccessMac);
        @signal[toneOutcome](type=int);
        @signal[backoffSlots](type=int);
        @statistic[toneOutcome](record=vector);
        @statistic[backoffSlots](record=vector);
    gates:
        input toneIn @directIn;
}
