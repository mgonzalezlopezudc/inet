// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;
import inet.common.TagBase;
import inet.linklayer.common.MacAddress;

namespace inet;

enum AcousticFamaFrameType
{
    ACOUSTIC_FAMA_RTS = 1;
    ACOUSTIC_FAMA_CTS = 2;
    ACOUSTIC_FAMA_DATA = 3;
    ACOUSTIC_FAMA_ACK = 4;
    ACOUSTIC_FAMA_NACK = 5;
}

class AcousticFamaHeader extends FieldsChunk
{
    chunkLength = B(22);
    uint8_t version = 1;
    uint8_t frameType @enum(AcousticFamaFrameType) = ACOUSTIC_FAMA_RTS;
    MacAddress sourceAddress;
    MacAddress destinationAddress;
    uint32_t exchangeSequence;
    uint16_t payloadLength;
    uint16_t etherType;
}

class AcousticFamaTrailer extends FieldsChunk
{
    chunkLength = B(4);
    uint32_t fcs;
}

class AcousticFamaIdentityInd extends TagBase
{
    MacAddress sourceAddress;
    MacAddress destinationAddress;
    uint32_t exchangeSequence;
}
