//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"
#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/transportlayer/btp/BtpHeader_m.h"

namespace inet {

/**
 * Serializer and deserializer for ETSI BTP-A and BTP-B 4-byte headers.
 */
class BtpHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    /**
     * Serializes a BtpAHeader or BtpBHeader into network byte order.
     *
     * @param stream Output byte stream.
     * @param chunk Header chunk to serialize.
     */
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override
    {
        const auto header = staticPtrCast<const BtpHeader>(chunk);
        stream.writeUint16Be(header->getDestinationPort());
        const auto interactive = dynamicPtrCast<const BtpAHeader>(header);
        stream.writeUint16Be(interactive ? interactive->getSourcePort() : staticPtrCast<const BtpBHeader>(header)->getDestinationPortInfo());
    }

    /**
     * Deserializes a BtpAHeader or BtpBHeader from network byte order.
     *
     * @param stream Input byte stream.
     * @param type Dynamic chunk type requesting either BtpAHeader or BtpBHeader.
     * @return Newly deserialized BTP header chunk.
     */
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& type) const override
    {
        const auto destinationPort = stream.readUint16Be();
        const auto parameter = stream.readUint16Be();
        if (type == typeid(BtpAHeader)) {
            auto header = makeShared<BtpAHeader>();
            header->setDestinationPort(destinationPort);
            header->setSourcePort(parameter);
            return header;
        }
        auto header = makeShared<BtpBHeader>();
        header->setDestinationPort(destinationPort);
        header->setDestinationPortInfo(parameter);
        return header;
    }
};

Register_Serializer(BtpAHeader, BtpHeaderSerializer);
Register_Serializer(BtpBHeader, BtpHeaderSerializer);

} // namespace inet
