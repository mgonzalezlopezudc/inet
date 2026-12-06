//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace inet::flexray;

// FlexRay Protocol Specification v3.0.1, §4.2.
class FlexRayHeader extends FieldsChunk
{
    chunkLength = B(5);
    bool reserved = false;
    bool payloadPreamble = false;
    bool nonNull = false;
    bool sync = false;
    bool startup = false;
    uint16_t frameId;
    uint8_t payloadWords;
    uint16_t headerCrc;
    uint8_t cycleCount;
}

// FlexRay Protocol Specification v3.0.1, §4.4.
class FlexRayTrailer extends FieldsChunk
{
    chunkLength = B(3);
    uint32_t frameCrc;
}
