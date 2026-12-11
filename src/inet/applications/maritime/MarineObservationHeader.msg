// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace inet;

// Project-local observation record header. Multibyte fields use network byte order.
class MarineObservationHeader extends FieldsChunk
{
    chunkLength = B(23);
    uint8_t version = 1;
    uint32_t sourceId = 0;
    uint64_t sequence = 0;
    uint64_t creationTimeNs = 0;
    uint16_t payloadLength = 0;
}
