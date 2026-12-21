// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticthreshold;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

// Threshold reception for generic transmissions over a dimensional acoustic medium.
// The radio selects the receiver analog model, which supplies the listening band
// and sensitivity. Energy detection is independent of the decoding threshold.
//
module AcousticReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        double energyDetection @unit(dBm) = default(-85dBm); // Received power threshold for declaring the listening band busy.
        snirThreshold = default(3dB);
        @class(GenericReceiver);
        @display("i=maritime/acoustic_rx");
}
