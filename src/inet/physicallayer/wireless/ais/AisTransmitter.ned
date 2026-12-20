// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.ais;

import inet.physicallayer.wireless.common.base.packetlevel.TransmitterBase;
import inet.physicallayer.wireless.common.contract.packetlevel.ITransmitter;

// Derives airtime from the encoded VHF frame length at 9600 bits per second plus the
// ramp-up time. The MAC supplies the frequency band and transmit power for each frame.
//
module AisTransmitter extends TransmitterBase like ITransmitter
{
    parameters:
        int rampUpBits = default(8); // Ramp-up duration in AIS bit periods at 9600 bits per second.
        @class(AisTransmitter);
        @display("i=block/wtx");
}
