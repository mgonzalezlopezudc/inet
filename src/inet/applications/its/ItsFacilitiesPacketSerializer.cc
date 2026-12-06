//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/CamPacket_m.h"
#include "inet/applications/its/DenmPacket_m.h"
#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"
#include "inet/common/packet/serializer/FieldsChunkSerializer.h"

namespace inet::its {

CamPacket::CamPacket(const Cam& cam) : cam(cam)
{
    const auto bytes = cam.encode();
    setChunkLength(B(bytes.size()));
    serializedData.writeBytes(bytes);
}

DenmPacket::DenmPacket(const Denm& denm) : denm(denm)
{
    const auto bytes = denm.encode();
    setChunkLength(B(bytes.size()));
    serializedData.writeBytes(bytes);
}

namespace {

void packPayload(cCommBuffer *buffer, const std::vector<uint8_t>& bytes)
{
    const int size = bytes.size();
    buffer->pack(size);
    buffer->pack(bytes.data(), size);
}

std::vector<uint8_t> unpackPayload(cCommBuffer *buffer)
{
    int size;
    buffer->unpack(size);
    if (size < 0)
        throw cRuntimeError("Invalid ITS facilities payload size: %d", size);
    std::vector<uint8_t> bytes(size);
    buffer->unpack(bytes.data(), size);
    return bytes;
}

class ItsFacilitiesPacketSerializer : public FieldsChunkSerializer
{
  protected:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override
    {
        if (const auto cam = dynamicPtrCast<const CamPacket>(chunk))
            stream.writeBytes(cam->getCam().encode());
        else
            stream.writeBytes(staticPtrCast<const DenmPacket>(chunk)->getDenm().encode());
    }

    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& type) const override
    {
        std::vector<uint8_t> bytes;
        const B length = stream.getRemainingLength();
        stream.readBytes(bytes, length);
        if (type == typeid(CamPacket)) {
            auto pdu = makeShared<CamPacket>();
            pdu->setCam(Cam::decode(bytes));
            return pdu;
        }
        auto pdu = makeShared<DenmPacket>();
        pdu->setDenm(Denm::decode(bytes));
        return pdu;
    }
};

} // namespace

Register_Serializer(CamPacket, ItsFacilitiesPacketSerializer);
Register_Serializer(DenmPacket, ItsFacilitiesPacketSerializer);

void doParsimPacking(cCommBuffer *buffer, const Cam& cam)
{
    packPayload(buffer, cam.encode());
}

void doParsimUnpacking(cCommBuffer *buffer, Cam& cam)
{
    cam = Cam::decode(unpackPayload(buffer));
}

void doParsimPacking(cCommBuffer *buffer, const Denm& denm)
{
    packPayload(buffer, denm.encode());
}

void doParsimUnpacking(cCommBuffer *buffer, Denm& denm)
{
    denm = Denm::decode(unpackPayload(buffer));
}

} // namespace inet::its
