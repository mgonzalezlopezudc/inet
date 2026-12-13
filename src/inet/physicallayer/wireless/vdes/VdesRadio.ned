// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.radio.packetlevel.Radio;

// Pairs the VDES transmitter and receiver on a scalar radio. Use the service-specific
// radio port to select the channel, bandwidth and station connections.
//
module VdesRadio extends Radio
{
    parameters:
        transmitter.typename = default("VdesTransmitter");
        receiver.typename = default("VdesReceiver");
}
