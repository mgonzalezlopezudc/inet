// SPDX-License-Identifier: GPL-2.0-or-later

// Compiled only in the isolated INETMANET comparison.
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"
#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/routing/extras/olsr/OlrsPkt_m.h"

namespace inet::inetmanet {

namespace {

constexpr int PACKET_HEADER_BYTES = 4;
constexpr int MESSAGE_HEADER_BYTES = 12;

int addressCount(int length)
{
    if (length < 0 || length % 4 != 0 || length / 4 > OLSR_MAX_ADDRS)
        throw cRuntimeError("Invalid address list in OLSR wire probe");
    return length / 4;
}

class OlsrIpv4WireSerializer : public FieldsChunkSerializer
{
    void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override
    {
        const auto packet = staticPtrCast<const OlsrPkt>(chunk);
        const auto length = packet->getChunkLength().get<B>();
        if (length < PACKET_HEADER_BYTES + MESSAGE_HEADER_BYTES || length > UINT16_MAX ||
            packet->msgArraySize() == 0 || packet->msgArraySize() > OLSR_MAX_MSGS ||
            packet->reduceFuncionality() || OlsrAddressSize::ADDR_SIZE != 4)
            throw cRuntimeError("Packet outside the OLSR IPv4 wire probe");
        stream.writeUint16Be(length);
        stream.writeUint16Be(static_cast<uint16_t>(packet->pkt_seq_num()));
        for (size_t i = 0; i < packet->msgArraySize(); ++i) {
            const auto& message = packet->msg(i);
            stream.writeByte(message.msg_type_);
            stream.writeByte(message.vtime_);
            stream.writeUint16Be(message.msg_size_);
            stream.writeIpv4Address(message.orig_addr_.toIpv4());
            stream.writeByte(message.ttl_);
            stream.writeByte(message.hop_count_);
            stream.writeUint16Be(message.msg_seq_num_);
            const auto bodyLength = message.msg_size_ - MESSAGE_HEADER_BYTES;
            if (message.msg_type_ == OLSR_HELLO_MSG) {
                const auto& hello = message.msg_body_.hello_;
                if (hello.count < 0 || hello.count > OLSR_MAX_HELLOS)
                    throw cRuntimeError("Invalid link block count in OLSR wire probe");
                stream.writeUint16Be(0);
                stream.writeByte(hello.htime_);
                stream.writeByte(hello.willingness_);
                int bodyBytes = 4;
                for (int link = 0; link < hello.count; ++link) {
                    const auto& block = hello.hello_body_[link];
                    if (block.count != addressCount(block.link_msg_size_ - 4))
                        throw cRuntimeError("Inconsistent OLSR wire probe link block");
                    stream.writeByte(block.link_code_);
                    stream.writeByte(0);
                    stream.writeUint16Be(block.link_msg_size_);
                    for (int address = 0; address < block.count; ++address)
                        stream.writeIpv4Address(block.nb_iface_addrs_[address].iface_address_.toIpv4());
                    bodyBytes += block.link_msg_size_;
                }
                if (bodyBytes != bodyLength)
                    throw cRuntimeError("Inconsistent OLSR wire probe HELLO size");
            }
            else if (message.msg_type_ == OLSR_TC_MSG) {
                const auto& tc = message.msg_body_.tc_;
                if (tc.count != addressCount(bodyLength - 4))
                    throw cRuntimeError("Inconsistent OLSR wire probe TC size");
                stream.writeUint16Be(tc.ansn_);
                stream.writeUint16Be(0);
                for (int address = 0; address < tc.count; ++address)
                    stream.writeIpv4Address(tc.nb_main_addrs_[address].iface_address_.toIpv4());
            }
            else if (message.msg_type_ == OLSR_MID_MSG) {
                const auto& mid = message.msg_body_.mid_;
                if (mid.count != addressCount(bodyLength))
                    throw cRuntimeError("Inconsistent OLSR wire probe MID size");
                for (int address = 0; address < mid.count; ++address)
                    stream.writeIpv4Address(mid.iface_addrs_[address].toIpv4());
            }
            else
                throw cRuntimeError("Message type outside the OLSR IPv4 wire probe");
        }
    }

    const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info&) const override
    {
        auto packet = makeShared<OlsrPkt>();
        const auto length = stream.getRemainingLength().get<B>();
        packet->setChunkLength(B(length));
        try {
            if (length < PACKET_HEADER_BYTES + MESSAGE_HEADER_BYTES || length > UINT16_MAX ||
                stream.readUint16Be() != length)
                throw cRuntimeError("Invalid OLSR packet size");
            const auto sequence = stream.readUint16Be();
            packet->setPkt_seq_num(sequence < 0x8000 ? sequence : static_cast<int>(sequence) - 0x10000);
            while (stream.getRemainingLength() != b(0)) {
                const auto available = stream.getRemainingLength().get<B>();
                if (available < MESSAGE_HEADER_BYTES || packet->msgArraySize() == OLSR_MAX_MSGS)
                    throw cRuntimeError("Invalid OLSR message count or size");
                OlsrMsg message;
                message.msg_type_ = stream.readByte();
                message.vtime_ = stream.readByte();
                message.msg_size_ = stream.readUint16Be();
                if (message.msg_size_ < MESSAGE_HEADER_BYTES || message.msg_size_ > available)
                    throw cRuntimeError("Invalid OLSR message size");
                message.orig_addr_ = stream.readIpv4Address();
                message.ttl_ = stream.readByte();
                message.hop_count_ = stream.readByte();
                message.msg_seq_num_ = stream.readUint16Be();
                int remaining = message.msg_size_ - MESSAGE_HEADER_BYTES;
                switch (message.msg_type_) {
                    case OLSR_HELLO_MSG: {
                        auto& hello = message.hello();
                        if (remaining < 4)
                            throw cRuntimeError("Truncated OLSR HELLO");
                        stream.readUint16Be();
                        hello.htime_ = stream.readByte();
                        hello.willingness_ = stream.readByte();
                        remaining -= 4;
                        while (remaining != 0) {
                            if (remaining < 4 || hello.count == OLSR_MAX_HELLOS)
                                throw cRuntimeError("Invalid OLSR link block count");
                            auto& block = hello.hello_body_[hello.count++];
                            block.link_code_ = stream.readByte();
                            stream.readByte();
                            block.link_msg_size_ = stream.readUint16Be();
                            if (block.link_msg_size_ > remaining)
                                throw cRuntimeError("Truncated OLSR link block");
                            block.count = addressCount(block.link_msg_size_ - 4);
                            for (int i = 0; i < block.count; ++i)
                                block.nb_iface_addr(i) = stream.readIpv4Address();
                            remaining -= block.link_msg_size_;
                        }
                        break;
                    }
                    case OLSR_TC_MSG: {
                        auto& tc = message.tc();
                        tc.count = addressCount(remaining - 4);
                        tc.ansn_ = stream.readUint16Be();
                        stream.readUint16Be();
                        for (int i = 0; i < tc.count; ++i)
                            tc.nb_main_addr(i) = stream.readIpv4Address();
                        break;
                    }
                    case OLSR_MID_MSG: {
                        auto& mid = message.mid();
                        mid.count = addressCount(remaining);
                        for (int i = 0; i < mid.count; ++i)
                            mid.iface_addr(i) = stream.readIpv4Address();
                        break;
                    }
                    default:
                        throw cRuntimeError("Message type outside the OLSR IPv4 wire probe");
                }
                packet->appendMsg(message);
            }
        }
        catch (const cRuntimeError&) {
            stream.seek(stream.getPosition() + stream.getRemainingLength());
            packet->markIncorrect();
        }
        return packet;
    }
};

} // namespace

Register_Serializer(OlsrPkt, OlsrIpv4WireSerializer);

static void checkOlsrIpv4WireVector()
{
    // RFC 3626 field layouts with one HELLO block, one TC and one MID.
    const std::vector<uint8_t> golden{
        0x00, 0x40, 0xff, 0xfe,
        1, 0x84, 0, 24, 192, 0, 2, 1, 1, 0, 0x00, 0x80,
        0, 0, 0x05, 3, 0x06, 0, 0, 8, 192, 0, 2, 2,
        2, 0x84, 0, 20, 192, 0, 2, 1, 255, 0, 0x00, 0x81,
        0x12, 0x34, 0, 0, 192, 0, 2, 3,
        3, 0x84, 0, 16, 192, 0, 2, 1, 255, 0, 0x00, 0x82,
        192, 0, 2, 4,
    };
    Packet source("independent OLSR IPv4 vector", makeShared<BytesChunk>(golden));
    auto packet = source.peekAtFront<OlsrPkt>(B(golden.size()));
    if (packet->pkt_seq_num() != -2 || packet->msgArraySize() != 3 ||
        packet->msg(0).msg_body_.hello_.hello_body_[0].nb_iface_addrs_[0].iface_address_.toIpv4() != Ipv4Address("192.0.2.2") ||
        packet->msg(1).msg_body_.tc_.ansn_ != 0x1234 ||
        packet->msg(2).msg_body_.mid_.iface_addrs_[0].toIpv4() != Ipv4Address("192.0.2.4"))
        throw cRuntimeError("Independent OLSR IPv4 vector decoded incorrectly");

    auto reconstructed = makeShared<OlsrPkt>();
    reconstructed->setChunkLength(B(golden.size()));
    reconstructed->setPkt_seq_num(packet->pkt_seq_num());
    for (size_t i = 0; i < packet->msgArraySize(); ++i)
        reconstructed->appendMsg(packet->msg(i));
    Packet output("reconstructed OLSR packet", reconstructed);
    if (output.peekDataAsBytes()->getBytes() != golden)
        throw cRuntimeError("Independent OLSR IPv4 vector did not match serializer output");

    auto invalid = golden;
    invalid[23] = 2; // The HELLO block length cannot be smaller than its header.
    Packet malformed("invalid OLSR link block", makeShared<BytesChunk>(invalid));
    if (malformed.peekAtFront<OlsrPkt>(B(invalid.size()), Chunk::PF_ALLOW_INCORRECT)->isCorrect())
        throw cRuntimeError("Malformed OLSR IPv4 vector was accepted");
}

EXECUTE_ON_SIMULATION_LIFECYCLE_EVENT(LF_POST_NETWORK_SETUP, checkOlsrIpv4WireVector(););

} // namespace inet::inetmanet
