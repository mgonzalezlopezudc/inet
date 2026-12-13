//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.packet.chunk.Chunk;

namespace inet;

//
// Common 4-byte base chunk for ETSI Basic Transport Protocol headers.
//
// Extended by ~BtpAHeader (interactive BTP-A) and ~BtpBHeader (non-interactive
// BTP-B) per ETSI EN 302 636-5-1.
//
// @see ~BtpAHeader, ~BtpBHeader, ~Btp
//
class BtpHeader extends FieldsChunk
{
    chunkLength = B(4);
    uint16_t destinationPort; // Well-known or application-specific 16-bit BTP destination port.
}

//
// ETSI BTP-A header (4 bytes) for interactive point-to-point transport.
//
// Carries both the destination port (inherited from ~BtpHeader) and a 16-bit
// source port for reply routing.
//
// @see ~BtpHeader, ~BtpBHeader, ~Btp
//
class BtpAHeader extends BtpHeader
{
    uint16_t sourcePort; // 16-bit BTP source port at the originating station.
}

//
// ETSI BTP-B header (4 bytes) for non-interactive one-way facilities transport.
//
// Used by CAM, DENM, MAPEM, and SPATEM services. Carries the destination port
// (inherited from ~BtpHeader) and 16 bits of destination port info.
//
// @see ~BtpHeader, ~BtpAHeader, ~Btp
//
class BtpBHeader extends BtpHeader
{
    uint16_t destinationPortInfo; // Additional protocol-specific destination port information (typically 0).
}
