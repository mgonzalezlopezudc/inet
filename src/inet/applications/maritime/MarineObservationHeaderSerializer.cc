// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationHeaderSerializer.h"

#include "inet/applications/maritime/MarineObservationHeader_m.h"
#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"

namespace inet {

Register_Serializer(MarineObservationHeader, MarineObservationHeaderSerializer);

void MarineObservationHeaderSerializer::serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const
{
    const auto& header = staticPtrCast<const MarineObservationHeader>(chunk);
    if (header->getChunkLength() != B(23))
        throw cRuntimeError("Marine observation header must be 23 bytes");
    stream.writeByte(header->getVersion());
    stream.writeUint32Be(header->getSourceId());
    stream.writeUint64Be(header->getSequence());
    stream.writeUint64Be(header->getCreationTimeNs());
    stream.writeUint16Be(header->getPayloadLength());
}

const Ptr<Chunk> MarineObservationHeaderSerializer::deserializeFields(MemoryInputStream& stream, const std::type_info&) const
{
    auto header = makeShared<MarineObservationHeader>();
    header->setVersion(stream.readByte());
    header->setSourceId(stream.readUint32Be());
    header->setSequence(stream.readUint64Be());
    header->setCreationTimeNs(stream.readUint64Be());
    header->setPayloadLength(stream.readUint16Be());
    return header;
}

} // namespace inet
