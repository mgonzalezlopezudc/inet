// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/underwaterrouting/UnderwaterRoutingHeader_m.h"
#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"
#include "inet/common/packet/serializer/FieldsChunkSerializer.h"

namespace inet {

class UnderwaterRoutingHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info&) const override;
};

Register_Serializer(UnderwaterRoutingHeader, UnderwaterRoutingHeaderSerializer);

void UnderwaterRoutingHeaderSerializer::serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const
{
    const auto& header = staticPtrCast<const UnderwaterRoutingHeader>(chunk);
    stream.writeUint8(header->getVersion());
    stream.writeUint8(header->getAlgorithm());
    stream.writeUint16Be(header->getRemainingHops());
    stream.writeUint32Be(header->getOriginId());
    stream.writeUint64Be(header->getSequence());
    stream.writeUint64Be(header->getCreationTimeTicks());
    if (UnderwaterRoutingHeader::usesCoordinates(header->getAlgorithm())) {
        for (int i = 0; i < 3; ++i)
            stream.writeUint32Be(header->getSourceMm(i));
        for (int i = 0; i < 3; ++i)
            stream.writeUint32Be(header->getTargetMm(i));
        for (int i = 0; i < 3; ++i)
            stream.writeUint32Be(header->getForwarderMm(i));
    }
    else
        stream.writeUint32Be(header->getPreviousDepthMm());
    stream.writeUint16Be(header->getPayloadBytes());
}

const Ptr<Chunk> UnderwaterRoutingHeaderSerializer::deserializeFields(MemoryInputStream& stream, const std::type_info&) const
{
    auto header = makeShared<UnderwaterRoutingHeader>();
    header->setVersion(stream.readUint8());
    header->setAlgorithm(stream.readUint8());
    header->setRemainingHops(stream.readUint16Be());
    header->setOriginId(stream.readUint32Be());
    header->setSequence(stream.readUint64Be());
    header->setCreationTimeTicks(stream.readUint64Be());
    if (UnderwaterRoutingHeader::usesCoordinates(header->getAlgorithm())) {
        // Sign-extend the two's complement value before narrowing to int32_t.
        auto readCoordinate = [&]() {
            int64_t value = stream.readUint32Be();
            return static_cast<int32_t>(value >= 0x80000000LL ? value - 0x100000000LL : value);
        };
        for (int i = 0; i < 3; ++i)
            header->setSourceMm(i, readCoordinate());
        for (int i = 0; i < 3; ++i)
            header->setTargetMm(i, readCoordinate());
        for (int i = 0; i < 3; ++i)
            header->setForwarderMm(i, readCoordinate());
    }
    else
        header->setPreviousDepthMm(stream.readUint32Be());
    header->setPayloadBytes(stream.readUint16Be());
    return header;
}

} // namespace inet
