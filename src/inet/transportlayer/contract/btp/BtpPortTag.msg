//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;

namespace inet;

//
// Base tag carrying ETSI Basic Transport Protocol (BTP) port metadata across
// the boundary between ~Btp and Facilities services.
//
// @see ~Btp, ~BtpReq, ~BtpInd, ~BtpHeader
//
class BtpPortTag extends TagBase
{
    bool interactive = false;          // True for BTP-A (interactive, carries sourcePort); false for BTP-B (non-interactive, carries destinationPortInfo).
    uint16_t sourcePort = 0;           // Source BTP port (used when interactive is true).
    uint16_t destinationPort = 0;      // Destination BTP port (e.g., 2001 CAM, 2002 DENM, 2003 MAPEM, 2004 SPATEM).
    uint16_t destinationPortInfo = 0;  // Additional BTP-B destination port information (used when interactive is false).
}

//
// Request tag attached by upper-layer Facilities services to specify BTP
// encapsulation parameters for an outgoing datagram.
//
// @see ~Btp, ~BtpPortTag, ~BtpInd
//
class BtpReq extends BtpPortTag
{
}

//
// Indication tag attached by ~Btp to incoming packets delivered to upper-layer
// Facilities services, reporting the decoded BTP header fields.
//
// @see ~Btp, ~BtpPortTag, ~BtpReq
//
class BtpInd extends BtpPortTag
{
}
