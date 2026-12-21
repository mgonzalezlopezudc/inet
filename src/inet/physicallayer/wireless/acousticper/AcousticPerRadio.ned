// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticper;

import inet.physicallayer.wireless.generic.GenericRadio;

// Uses a matched transmitter and receiver for packet error rate (PER) experiments. Use a
// dedicated AcousticPerMedium with compatible radios. The selected SNIR statistic and
// packet format must match the metadata accompanying the probability table.
//
module AcousticPerRadio extends GenericRadio
{
    parameters:
        string profileId; // Identifier matching the transmitter, receiver and packet error metadata.
        int payloadLength @unit(b); // Payload size in bits for which the error profile is valid.
        double profileBitrate @unit(bps); // Bit rate assumed by the packet error profile.
        string tableFile; // CSV file of SNIR in decibels and packet error probability.
        string metadataFile; // Profile metadata specifying the frame, channel and timing assumed by the table.
        string snirStatistic @enum("min", "mean") = default("mean"); // Use minimum or mean SNIR as specified by the table profile.
        signalAnalogRepresentation = "dimensional";
        transmitter.typename = "AcousticPerTransmitter";
        receiver.typename = "AcousticPerReceiver";
        transmitter.profileId = this.profileId;
        transmitter.payloadLength = this.payloadLength;
        transmitter.profileBitrate = this.profileBitrate;
        transmitter.metadataFile = this.metadataFile;
        receiver.profileId = this.profileId;
        receiver.payloadLength = this.payloadLength;
        receiver.profileBitrate = this.profileBitrate;
        receiver.tableFile = this.tableFile;
        receiver.metadataFile = this.metadataFile;
        receiver.snirStatistic = this.snirStatistic;
        @class(AcousticPerRadio);
        @display("i=maritime/acoustic_radio");
}
