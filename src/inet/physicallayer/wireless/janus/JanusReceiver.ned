// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

// Reuses generic reception decisions with a configurable minimum SNIR.
module JanusReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        double energyDetection @unit(dBm) = default(-87dBm); // Received power threshold for declaring the listening band busy.
        snirThreshold = default(3dB);
        snirThresholdMode = "min";
        @class(GenericReceiver);
        @display("i=maritime/acoustic_rx");
}
