// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

// Uses mean signal-to-noise-and-interference ratio for reception decisions. Link ID 19
// has an additional symbol quality check when interference is enabled. The received band
// is reported to the MAC.
//
module VdesReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        double energyDetection @unit(dBm); // Received power threshold for declaring the listening band busy.
        snirThresholdMode = "mean";
        snirThreshold = default(6dB);
        *.ignoreInterference = default(this.ignoreInterference);
        @class(VdesReceiver);
}
