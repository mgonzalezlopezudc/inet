// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticper;

import inet.physicallayer.wireless.generic.GenericTransmitter;

module AcousticPerTransmitter extends GenericTransmitter
{
    parameters:
        string profileId;
        int payloadLength @unit(b);
        double profileBitrate @unit(bps);
        string metadataFile;
        @class(AcousticPerTransmitter);
}
