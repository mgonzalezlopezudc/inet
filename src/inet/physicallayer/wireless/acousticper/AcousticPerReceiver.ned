// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticper;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

// Makes a whole-packet reception decision using an empirical packet error rate table.
// The frame, band and SNIR statistic must match the table metadata. The receiver
// interpolates in decibels and uses the nearest endpoint outside the sampled range.
//
module AcousticPerReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        double energyDetection @unit(dBm) = default(-85dBm); // Received power threshold for declaring the listening band busy.
        snirThreshold = default(-100dB); // Unused; the table supplies the outcome probability.
        string profileId; // Identifier matching the transmitter, receiver and packet error metadata.
        int payloadLength @unit(b); // Payload size in bits for which the error profile is valid.
        double profileBitrate @unit(bps); // Bit rate assumed by the packet error profile.
        string tableFile; // CSV file of SNIR in decibels and packet error probability.
        string metadataFile; // Profile metadata specifying the frame, channel and timing assumed by the table.
        string snirStatistic @enum("min", "mean"); // Use minimum or mean SNIR as specified by the table profile.
        @class(AcousticPerReceiver);
        @display("i=maritime/acoustic_rx");
}
