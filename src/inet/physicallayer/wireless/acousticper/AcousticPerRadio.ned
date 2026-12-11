// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticper;

import inet.physicallayer.wireless.generic.GenericRadio;

// Opt-in radio: all radios on its medium use the paired PER implementation.
module AcousticPerRadio extends GenericRadio
{
    parameters:
        string profileId;
        int payloadLength @unit(b);
        double profileBitrate @unit(bps);
        string tableFile;
        string metadataFile;
        string snirStatistic @enum("min", "mean") = default("mean");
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
}
