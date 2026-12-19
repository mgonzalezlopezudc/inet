// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/linklayer/acousticfama/AcousticFamaFrameCodec.h"

#include <limits>

#include "inet/common/ProtocolGroup.h"
#include "inet/common/checksum/Checksum.h"
#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"
#include "inet/common/packet/serializer/FieldsChunkSerializer.h"

namespace inet {

const Protocol acousticFamaProtocol("acousticFama", "Acoustic Slotted FAMA research frame");

namespace {

const B HEADER_LENGTH(22);
const B TRAILER_LENGTH(4);
const B MAX_PAYLOAD_LENGTH(std::numeric_limits<uint16_t>::max());
constexpr int GENERIC_PHY_FAMA_PROTOCOL_NUMBER = 1016;

/**
 * @ingroup maritime_acoustic
 *
 * Encodes the control and data header shared by the modeled FAMA exchanges.
 */
class AcousticFamaHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override
    {
        const auto header = staticPtrCast<const AcousticFamaHeader>(chunk);
        stream.writeUint8(header->getVersion());
        stream.writeUint8(header->getFrameType());
        stream.writeMacAddress(header->getSourceAddress());
        stream.writeMacAddress(header->getDestinationAddress());
        stream.writeUint32Be(header->getExchangeSequence());
        stream.writeUint16Be(header->getPayloadLength());
        stream.writeUint16Be(header->getEtherType());
    }

    const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info&) const override
    {
        auto header = makeShared<AcousticFamaHeader>();
        header->setVersion(stream.readUint8());
        header->setFrameType(stream.readUint8());
        header->setSourceAddress(stream.readMacAddress());
        header->setDestinationAddress(stream.readMacAddress());
        header->setExchangeSequence(stream.readUint32Be());
        header->setPayloadLength(stream.readUint16Be());
        header->setEtherType(stream.readUint16Be());
        return header;
    }
};

/**
 * @ingroup maritime_acoustic
 *
 * Carries the frame check sequence used to validate a complete FAMA frame.
 */
class AcousticFamaTrailerSerializer : public FieldsChunkSerializer
{
  protected:
    void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override
    {
        stream.writeUint32Be(staticPtrCast<const AcousticFamaTrailer>(chunk)->getFcs());
    }

    const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info&) const override
    {
        auto trailer = makeShared<AcousticFamaTrailer>();
        trailer->setFcs(stream.readUint32Be());
        return trailer;
    }
};

bool validBodyLength(b length)
{
    return length >= HEADER_LENGTH && length <= HEADER_LENGTH + MAX_PAYLOAD_LENGTH &&
           length.get<b>() % 8 == 0;
}

bool validHeader(const AcousticFamaHeader& header, b payloadLength)
{
    const auto& source = header.getSourceAddress();
    const auto& destination = header.getDestinationAddress();
    const bool validDest = !destination.isUnspecified() &&
        (!destination.isMulticast() || (header.getFrameType() == ACOUSTIC_FAMA_DATA && destination.isBroadcast()));
    if ((header.getVersion() != 1 && (header.getVersion() != 2 || header.getFrameType() != ACOUSTIC_FAMA_DATA)) ||
        source.isUnspecified() || !validDest || source.isMulticast() || source == destination ||
        payloadLength != B(header.getPayloadLength()))
        return false;
    switch (header.getFrameType()) {
        case ACOUSTIC_FAMA_RTS:
        case ACOUSTIC_FAMA_CTS:
        case ACOUSTIC_FAMA_ACK:
        case ACOUSTIC_FAMA_NACK:
            return payloadLength == B(0) && header.getEtherType() == 0;
        case ACOUSTIC_FAMA_DATA:
            return ProtocolGroup::getEthertypeProtocolGroup()->findProtocol(header.getEtherType()) != nullptr;
        default:
            return false;
    }
}

} // namespace

Register_Serializer(AcousticFamaHeader, AcousticFamaHeaderSerializer);
Register_Serializer(AcousticFamaTrailer, AcousticFamaTrailerSerializer);
EXECUTE_PRE_NETWORK_SETUP(
    auto group = ProtocolGroup::getInetPhyProtocolGroup();
    if (group->findProtocol(GENERIC_PHY_FAMA_PROTOCOL_NUMBER) != nullptr)
        throw cRuntimeError("INET PHY protocol number %d already registered", GENERIC_PHY_FAMA_PROTOCOL_NUMBER);
    group->addProtocol(GENERIC_PHY_FAMA_PROTOCOL_NUMBER, &acousticFamaProtocol);
);

void appendAcousticFamaFcs(Packet& packet)
{
    const auto length = packet.getDataLength();
    if (packet.hasBitError() || !validBodyLength(length))
        throw cRuntimeError("Invalid acoustic FAMA frame body");
    const auto header = packet.peekAtFront<AcousticFamaHeader>(HEADER_LENGTH);
    if (!validHeader(*header, length - HEADER_LENGTH))
        throw cRuntimeError("Invalid acoustic FAMA frame header");
    if (header->getVersion() == 2) {
        auto prefix = makeShared<AcousticFamaTrailer>();
        const auto bytes = packet.peekDataAsBytes();
        prefix->setFcs(crc32_iso_hdlc(bytes->getBytes().data(), HEADER_LENGTH.get<B>()));
        packet.insertDataAt(prefix, HEADER_LENGTH);
    }
    const auto body = packet.peekDataAsBytes();
    auto trailer = makeShared<AcousticFamaTrailer>();
    trailer->setFcs(crc32_iso_hdlc(body->getBytes()));
    packet.insertAtBack(trailer);
}

Ptr<const AcousticFamaHeader> readAcousticFamaFrame(const Packet& packet)
{
    const auto bodyLength = packet.getDataLength() - TRAILER_LENGTH;
    if (packet.hasBitError() || bodyLength < HEADER_LENGTH || bodyLength.get<b>() % 8 != 0)
        return nullptr;
    try {
        const auto header = packet.peekAtFront<AcousticFamaHeader>(HEADER_LENGTH);
        const auto prefixLength = header->getVersion() == 2 ? TRAILER_LENGTH : B(0);
        const auto trailer = packet.peekAtBack<AcousticFamaTrailer>(TRAILER_LENGTH);
        const auto frame = packet.peekDataAsBytes();
        if (trailer->getFcs() != crc32_iso_hdlc(frame->getBytes().data(), bodyLength.get<B>()) ||
            !validBodyLength(bodyLength - prefixLength) || !validHeader(*header, bodyLength - HEADER_LENGTH - prefixLength) ||
            (prefixLength != B(0) && !readAcousticFamaIdentity(packet)))
            return nullptr;
        return header;
    }
    catch (const cRuntimeError&) {
        return nullptr;
    }
}

Ptr<const AcousticFamaHeader> readAcousticFamaIdentity(const Packet& packet)
{
    if (packet.getDataLength() < HEADER_LENGTH + TRAILER_LENGTH + TRAILER_LENGTH || packet.getDataLength().get<b>() % 8)
        return nullptr;
    try {
        const auto header = packet.peekAtFront<AcousticFamaHeader>(HEADER_LENGTH);
        const auto payloadLength = packet.getDataLength() - HEADER_LENGTH - TRAILER_LENGTH - TRAILER_LENGTH;
        if (header->getVersion() != 2 || !validHeader(*header, payloadLength))
            return nullptr;
        const auto prefix = packet.peekDataAt<AcousticFamaTrailer>(HEADER_LENGTH, TRAILER_LENGTH);
        const auto bytes = packet.peekDataAsBytes();
        return prefix->getFcs() == crc32_iso_hdlc(bytes->getBytes().data(), HEADER_LENGTH.get<B>()) ? header : nullptr;
    }
    catch (const cRuntimeError&) {
        return nullptr;
    }
}

} // namespace inet
