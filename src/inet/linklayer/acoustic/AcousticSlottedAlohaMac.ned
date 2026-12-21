// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

import inet.linklayer.acking.AckingMac;

// Unslotted AckingMac framing with an ideal common epoch and slot decisions.
// All peers on the medium must use the same no-ACK framing profile.
module AcousticSlottedAlohaMac extends AckingMac
{
    parameters:
        double epoch @unit(s) = default(0s); // Simulation time of the common slot origin for all participants.
        double slotDuration @unit(s) = default(2s); // Interval between consecutive slot boundaries.
        double guard @unit(s) = default(0.5s); // Time reserved to separate transmissions in adjacent slots.
        double probability = default(1); // Probability of transmitting a queued packet in an eligible slot.
        mtu = default(77B);
        headerLength = default(23B);
        fullDuplex = false;
        useAck = false;
        @class(AcousticSlottedAlohaMac);
        @display("i=maritime/acoustic_mac");
}
