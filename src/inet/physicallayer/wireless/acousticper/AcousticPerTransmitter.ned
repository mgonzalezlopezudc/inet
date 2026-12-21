// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticper;

import inet.physicallayer.wireless.generic.GenericTransmitter;

// Attaches profile identity and payload size to acoustic transmissions so the receiver
// can check whether its packet error table applies. Use matching profile metadata on the
// paired radios.
//
module AcousticPerTransmitter extends GenericTransmitter
{
    parameters:
        string profileId; // Identifier matching the transmitter, receiver and packet error metadata.
        int payloadLength @unit(b); // Payload size in bits for which the error profile is valid.
        double profileBitrate @unit(bps); // Bit rate assumed by the packet error profile.
        string metadataFile; // Profile metadata specifying the frame, channel and timing assumed by the table.
        @class(AcousticPerTransmitter);
        @display("i=maritime/acoustic_tx");
}
