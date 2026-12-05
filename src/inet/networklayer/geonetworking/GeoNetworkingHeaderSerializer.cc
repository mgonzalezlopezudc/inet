//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/networklayer/geonetworking/GeoNetworkingHeaderSerializer.h"

#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"

namespace inet {

Register_Serializer(GeoNetworkingBasicHeader, GeoNetworkingHeaderSerializer);
Register_Serializer(GeoNetworkingCommonHeader, GeoNetworkingHeaderSerializer);
Register_Serializer(GeoNetworkingBeaconHeader, GeoNetworkingHeaderSerializer);
Register_Serializer(GeoNetworkingShbHeader, GeoNetworkingHeaderSerializer);
Register_Serializer(GeoNetworkingGbcHeader, GeoNetworkingHeaderSerializer);

void GeoNetworkingHeaderSerializer::writePosition(MemoryOutputStream& stream, const GeoNetworkingLongPositionVector& position)
{
    stream.writeUint16Be(position.addressControl);
    stream.writeMacAddress(position.address);
    stream.writeUint32Be(position.timestamp);
    stream.writeUint32Be(static_cast<uint32_t>(position.latitude));
    stream.writeUint32Be(static_cast<uint32_t>(position.longitude));
    stream.writeUint16Be((static_cast<uint16_t>(position.speed) & 0x7fff) | (position.accurate ? 0x8000 : 0));
    stream.writeUint16Be(position.heading);
}

GeoNetworkingLongPositionVector GeoNetworkingHeaderSerializer::readPosition(MemoryInputStream& stream)
{
    GeoNetworkingLongPositionVector position;
    position.addressControl = stream.readUint16Be();
    position.address = stream.readMacAddress();
    position.timestamp = stream.readUint32Be();
    position.latitude = static_cast<int32_t>(stream.readUint32Be());
    position.longitude = static_cast<int32_t>(stream.readUint32Be());
    auto encodedSpeed = stream.readUint16Be();
    position.accurate = (encodedSpeed & 0x8000) != 0;
    position.speed = (encodedSpeed & 0x7fff) - (encodedSpeed & 0x4000 ? 0x8000 : 0);
    position.heading = stream.readUint16Be();
    return position;
}

void GeoNetworkingHeaderSerializer::serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const
{
    if (auto basic = dynamicPtrCast<const GeoNetworkingBasicHeader>(chunk)) {
        stream.writeByte((basic->getVersion() << 4) | basic->getNextHeader());
        stream.writeByte(basic->getReserved());
        stream.writeByte(basic->getLifetime());
        stream.writeByte(basic->getRemainingHopLimit());
    }
    else if (auto common = dynamicPtrCast<const GeoNetworkingCommonHeader>(chunk)) {
        stream.writeByte((common->getNextHeader() << 4) | common->getNextHeaderReserved());
        stream.writeByte((common->getHeaderType() << 4) | common->getHeaderSubtype());
        stream.writeByte(common->getTrafficClass());
        stream.writeByte(common->getFlags());
        stream.writeUint16Be(common->getPayloadLength());
        stream.writeByte(common->getMaximumHopLimit());
        stream.writeByte(common->getReserved());
    }
    else if (auto beacon = dynamicPtrCast<const GeoNetworkingBeaconHeader>(chunk))
        writePosition(stream, beacon->getSourcePosition());
    else if (auto gbc = dynamicPtrCast<const GeoNetworkingGbcHeader>(chunk)) {
        stream.writeUint16Be(gbc->getSequenceNumber());
        stream.writeUint16Be(gbc->getReserved());
        writePosition(stream, gbc->getSourcePosition());
        const auto& area = gbc->getArea();
        stream.writeUint32Be(static_cast<uint32_t>(area.latitude));
        stream.writeUint32Be(static_cast<uint32_t>(area.longitude));
        stream.writeUint16Be(area.radius);
        stream.writeUint16Be(gbc->getDistanceB());
        stream.writeUint16Be(gbc->getAngle());
        stream.writeUint16Be(gbc->getAreaReserved());
    }
    else {
        auto shb = staticPtrCast<const GeoNetworkingShbHeader>(chunk);
        writePosition(stream, shb->getSourcePosition());
        stream.writeUint32Be(shb->getMediaDependentData());
    }
}

const Ptr<Chunk> GeoNetworkingHeaderSerializer::deserializeFields(MemoryInputStream& stream, const std::type_info& type) const
{
    if (type == typeid(GeoNetworkingBasicHeader)) {
        auto header = makeShared<GeoNetworkingBasicHeader>();
        auto first = stream.readByte();
        header->setVersion(first >> 4);
        header->setNextHeader(first & 15);
        header->setReserved(stream.readByte());
        header->setLifetime(stream.readByte());
        header->setRemainingHopLimit(stream.readByte());
        return header;
    }
    if (type == typeid(GeoNetworkingCommonHeader)) {
        auto header = makeShared<GeoNetworkingCommonHeader>();
        auto first = stream.readByte();
        auto second = stream.readByte();
        header->setNextHeader(first >> 4);
        header->setNextHeaderReserved(first & 15);
        header->setHeaderType(second >> 4);
        header->setHeaderSubtype(second & 15);
        header->setTrafficClass(stream.readByte());
        header->setFlags(stream.readByte());
        header->setPayloadLength(stream.readUint16Be());
        header->setMaximumHopLimit(stream.readByte());
        header->setReserved(stream.readByte());
        return header;
    }
    if (type == typeid(GeoNetworkingBeaconHeader)) {
        auto header = makeShared<GeoNetworkingBeaconHeader>();
        header->setSourcePosition(readPosition(stream));
        return header;
    }
    if (type == typeid(GeoNetworkingGbcHeader)) {
        auto header = makeShared<GeoNetworkingGbcHeader>();
        header->setSequenceNumber(stream.readUint16Be());
        header->setReserved(stream.readUint16Be());
        header->setSourcePosition(readPosition(stream));
        GeoNetworkingCircularArea area;
        area.latitude = static_cast<int32_t>(stream.readUint32Be());
        area.longitude = static_cast<int32_t>(stream.readUint32Be());
        area.radius = stream.readUint16Be();
        header->setArea(area);
        header->setDistanceB(stream.readUint16Be());
        header->setAngle(stream.readUint16Be());
        header->setAreaReserved(stream.readUint16Be());
        return header;
    }
    auto header = makeShared<GeoNetworkingShbHeader>();
    header->setSourcePosition(readPosition(stream));
    header->setMediaDependentData(stream.readUint32Be());
    return header;
}

} // namespace inet
