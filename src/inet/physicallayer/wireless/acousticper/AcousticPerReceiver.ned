// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticper;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

module AcousticPerReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        double energyDetection @unit(dBm) = default(-85dBm);
        snirThreshold = default(-100dB); // Unused; the table supplies the outcome probability.
        string profileId;
        int payloadLength @unit(b);
        double profileBitrate @unit(bps);
        string tableFile;
        string metadataFile;
        string snirStatistic @enum("min", "mean");
        @class(AcousticPerReceiver);
}
