//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayFrameSerializer.h"

#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"

namespace inet::flexray {

Register_Serializer(FlexRayHeader, FlexRayHeaderSerializer);
Register_Serializer(FlexRayTrailer, FlexRayTrailerSerializer);

// PS10 §4.5.1: shift each source bit in most-significant first.
static uint32_t updateCrc(uint32_t crc, uint32_t value, int bitCount, int width, uint32_t polynomial)
{
    const uint32_t topBit = 1U << (width - 1);
    const uint32_t mask = (topBit << 1) - 1;
    for (int bit = bitCount - 1; bit >= 0; bit--) {
        bool feedback = static_cast<bool>(crc & topBit) != static_cast<bool>(value & (1U << bit));
        crc = (crc << 1) & mask;
        if (feedback)
            crc ^= polynomial;
    }
    return crc;
}

uint16_t computeFlexRayHeaderCrc(const FlexRayHeader& header)
{
    // PS10 §§4.2.8 and 4.5.2: only these four fields are covered.
    uint32_t input = (header.getSync() << 19) | (header.getStartup() << 18) |
        (header.getFrameId() << 7) | header.getPayloadWords();
    return updateCrc(0x01A, input, 20, 11, 0x385);
}

uint32_t computeFlexRayFrameCrc(const std::vector<uint8_t>& bytes, FlexRayChannel channel)
{
    // PS10 §§4.4 and 4.5.3: bytes comprise header and payload, including all flags.
    uint32_t crc = channel == FlexRayChannel::A ? 0xFEDCBA : 0xABCDEF;
    for (auto byte : bytes)
        crc = updateCrc(crc, byte, 8, 24, 0x5D6DCB);
    return crc;
}

void FlexRayHeaderSerializer::serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const
{
    const auto& header = staticPtrCast<const FlexRayHeader>(chunk);
    if (header->getFrameId() > 2047 || header->getPayloadWords() > 127 ||
        header->getHeaderCrc() > 2047 || header->getCycleCount() > 63)
        throw cRuntimeError("FlexRay header field exceeds its wire width");
    stream.writeBit(header->getReserved());
    stream.writeBit(header->getPayloadPreamble());
    stream.writeBit(header->getNonNull());
    stream.writeBit(header->getSync());
    stream.writeBit(header->getStartup());
    stream.writeNBitsOfUint64Be(header->getFrameId(), 11);
    stream.writeNBitsOfUint64Be(header->getPayloadWords(), 7);
    stream.writeNBitsOfUint64Be(header->getHeaderCrc(), 11);
    stream.writeNBitsOfUint64Be(header->getCycleCount(), 6);
}

const Ptr<Chunk> FlexRayHeaderSerializer::deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const
{
    auto header = makeShared<FlexRayHeader>();
    header->setReserved(stream.readBit());
    header->setPayloadPreamble(stream.readBit());
    header->setNonNull(stream.readBit());
    header->setSync(stream.readBit());
    header->setStartup(stream.readBit());
    header->setFrameId(stream.readNBitsToUint64Be(11));
    header->setPayloadWords(stream.readNBitsToUint64Be(7));
    header->setHeaderCrc(stream.readNBitsToUint64Be(11));
    header->setCycleCount(stream.readNBitsToUint64Be(6));
    return header;
}

void FlexRayTrailerSerializer::serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const
{
    auto crc = staticPtrCast<const FlexRayTrailer>(chunk)->getFrameCrc();
    if (crc > 0xFFFFFF)
        throw cRuntimeError("FlexRay frame CRC exceeds its wire width");
    stream.writeNBitsOfUint64Be(crc, 24);
}

const Ptr<Chunk> FlexRayTrailerSerializer::deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const
{
    auto trailer = makeShared<FlexRayTrailer>();
    trailer->setFrameCrc(stream.readNBitsToUint64Be(24));
    return trailer;
}

} // namespace inet::flexray
