// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.janus;

import inet.physicallayer.wireless.common.base.packetlevel.TransmitterBase;
import inet.physicallayer.wireless.common.contract.packetlevel.ITransmitter;

// Models the acoustic burst duration of a baseline JANUS message from the preamble and
// encoded data chip counts. Use the same bandwidth as the containing radio.
//
module JanusTransmitter extends TransmitterBase like ITransmitter
{
    parameters:
        double bandwidth @unit(Hz) = default(parent.bandwidth); // The containing radio's supported bandwidth, used to derive baseline timing.
        @class(JanusTransmitter);
        @display("i=maritime/acoustic_tx");
}
