// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.base.packetlevel.TransmitterBase;
import inet.physicallayer.wireless.common.contract.packetlevel.ITransmitter;

// Maps the Link ID of a VDES frame to the modeled information block size, bandwidth and
// burst duration. Airtime includes training and ramp symbols.
//
module VdesTransmitter extends TransmitterBase like ITransmitter
{
    parameters:
        @class(VdesTransmitter);
        @display("i=block/wtx");
}
