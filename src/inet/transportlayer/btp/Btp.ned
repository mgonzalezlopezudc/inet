//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.transportlayer.btp;

import inet.common.SimpleModule;

// ETSI Basic Transport Protocol over one GeoNetworking router.
simple Btp extends SimpleModule
{
    parameters:
        object localPorts = default([]); // One distinct port for each pair of upper gates.
        @class(Btp);
        @display("i=block/transport");
        @signal[packetDropped](type=inet::Packet);
    gates:
        input upperLayerIn[];
        output upperLayerOut[];
        input lowerLayerIn;
        output lowerLayerOut;
}
