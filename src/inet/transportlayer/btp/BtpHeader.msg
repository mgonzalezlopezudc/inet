//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.packet.chunk.Chunk;

namespace inet;

class BtpHeader extends FieldsChunk
{
    chunkLength = B(4);
    uint16_t destinationPort;
}

class BtpAHeader extends BtpHeader
{
    uint16_t sourcePort;
}

class BtpBHeader extends BtpHeader
{
    uint16_t destinationPortInfo;
}
