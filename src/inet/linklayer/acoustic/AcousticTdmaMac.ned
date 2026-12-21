// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

import inet.linklayer.acking.AckingMac;

// Static ideal-clock TDMA using the no-ACK AckingMac framing profile.
module AcousticTdmaMac extends AckingMac
{
    parameters:
        double epoch @unit(s) = default(0s); // Simulation time of the common slot origin for all participants.
        double slotDuration @unit(s) = default(2s); // Interval between consecutive slot boundaries.
        double guard @unit(s) = default(0.5s); // Time reserved to separate transmissions in adjacent slots.
        int slotCount = default(2); // Number of slots in one repeating TDMA cycle.
        int assignedSlot = default(0); // Zero-based index of this node's slot in each cycle.
        mtu = default(77B);
        headerLength = default(23B);
        fullDuplex = false;
        useAck = false;
        @class(AcousticTdmaMac);
        @display("i=maritime/tdma_mac");
}
