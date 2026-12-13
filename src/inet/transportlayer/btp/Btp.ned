//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.transportlayer.btp;

import inet.common.SimpleModule;

//
// ETSI Basic Transport Protocol (BTP-A and BTP-B) over one ~GeoNetworking router.
//
// Implements ETSI EN 302 636-5-1 multiplexing between ITS facilities services
// (such as ~CamService, ~DenmService, ~MapemService, and ~SpatemService) and a
// ~GeoNetworking router. Each entry in `localPorts` binds a distinct 16-bit BTP
// destination port to the matching `(upperLayerIn[i], upperLayerOut[i])` gate
// pair and validates bound `BtpSocket` sessions. Outgoing packets tagged with
// ~BtpReq are encapsulated with ~BtpAHeader (interactive) or ~BtpBHeader
// (non-interactive); incoming packets are decapsulated and delivered with ~BtpInd.
//
// @see ~BtpHeader, ~BtpAHeader, ~BtpBHeader, ~BtpReq, ~BtpInd, ~GeoNetworking
//
simple Btp extends SimpleModule
{
    parameters:
        object localPorts = default([]); // Array of distinct 16-bit BTP port numbers (1..65535), one for each `upperLayerIn`/`upperLayerOut` gate pair.
        @class(Btp);
        @display("i=block/transport");
        @signal[packetDropped](type=inet::Packet); // Emitted when a packet has a missing/invalid BTP tag, unbound port, or malformed BTP header.
    gates:
        input upperLayerIn[]; // Incoming packets from upper-layer facilities services tagged with ~BtpReq.
        output upperLayerOut[]; // Outgoing decapsulated payloads delivered to the matching port's upper-layer gate with ~BtpInd.
        input lowerLayerIn; // Incoming GeoNetworking-decapsulated packets carrying ~BtpAHeader or ~BtpBHeader.
        output lowerLayerOut; // Outgoing BTP-encapsulated packets forwarded to ~GeoNetworking.
}
