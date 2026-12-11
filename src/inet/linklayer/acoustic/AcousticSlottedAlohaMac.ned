// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

import inet.linklayer.acking.AckingMac;

// Unslotted AckingMac framing with an ideal common epoch and slot decisions.
// All peers on the medium must use the same no-ACK framing profile.
module AcousticSlottedAlohaMac extends AckingMac
{
    parameters:
        double epoch @unit(s) = default(0s);
        double slotDuration @unit(s) = default(2s);
        double guard @unit(s) = default(0.5s);
        double probability = default(1);
        mtu = default(77B);
        headerLength = default(23B);
        fullDuplex = false;
        useAck = false;
        @class(AcousticSlottedAlohaMac);
}
