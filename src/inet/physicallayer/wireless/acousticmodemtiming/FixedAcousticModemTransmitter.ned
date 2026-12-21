// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticmodemtiming;

import inet.physicallayer.wireless.common.base.packetlevel.TransmitterBase;
import inet.physicallayer.wireless.common.contract.packetlevel.ITransmitter;

// Gives the 256-bit service unit one aggregate 3.9 s transmission interval.
module FixedAcousticModemTransmitter extends TransmitterBase like ITransmitter
{
    parameters:
        @class(FixedAcousticModemTransmitter);
        @display("i=maritime/acoustic_tx");
}
