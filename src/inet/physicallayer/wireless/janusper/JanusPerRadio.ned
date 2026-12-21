// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.janusper;

import inet.physicallayer.wireless.janus.JanusRadio;

// Baseline JANUS framing with whole-signal decisions on an AcousticPerMedium.
module JanusPerRadio extends JanusRadio
{
    parameters:
        string profileId; // Exact simulation identity of the selected baseline profile.
        string metadataFile; // Phased acoustic PER profile.
        string tableFile; // Tabulated synthetic packet error probabilities.
        string snirStatistic @enum("min", "mean") = default("mean"); // Use minimum or mean SNIR as specified by the table profile.
        centerFrequency = 11520Hz;
        bandwidth = 4160Hz;
        transmitter.typename = "JanusPerTransmitter";
        receiver.typename = "JanusPerReceiver";
        transmitter.profileId = this.profileId;
        transmitter.metadataFile = this.metadataFile;
        receiver.profileId = this.profileId;
        receiver.metadataFile = this.metadataFile;
        receiver.tableFile = this.tableFile;
        receiver.snirStatistic = this.snirStatistic;
        @class(JanusPerRadio);
        @display("i=maritime/acoustic_radio");
}
