// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

import inet.linklayer.acking.AckingMac;

// Static ideal-clock TDMA using the no-ACK AckingMac framing profile.
module AcousticTdmaMac extends AckingMac
{
    parameters:
        double epoch @unit(s) = default(0s);
        double slotDuration @unit(s) = default(2s);
        double guard @unit(s) = default(0.5s);
        int slotCount = default(2);
        int assignedSlot = default(0);
        mtu = default(77B);
        headerLength = default(23B);
        fullDuplex = false;
        useAck = false;
        @class(AcousticTdmaMac);
}
