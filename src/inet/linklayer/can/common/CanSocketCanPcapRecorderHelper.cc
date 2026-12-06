//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/common/CanSocketCanPcapRecorderHelper.h"

#include <memory>

#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanProtocol.h"

namespace inet {
namespace can {

Register_Class(CanSocketCanPcapRecorderHelper);

bool CanSocketCanPcapRecorderHelper::matchesLinkType(PcapLinkType pcapLinkType, const Protocol *protocol) const
{
    // Always convert so CC/FD frames get standard SocketCAN fixed-record padding (16 B / 72 B).
    return false;
}

PcapLinkType CanSocketCanPcapRecorderHelper::protocolToLinkType(const Protocol *protocol) const
{
    if (protocol != nullptr && *protocol == can::protocol)
        return LINKTYPE_CAN_SOCKETCAN;
    return LINKTYPE_INVALID;
}

Packet *CanSocketCanPcapRecorderHelper::tryConvertToLinkType(const Packet *packet, b frontOffset, b backOffset,
        PcapLinkType pcapLinkType, const Protocol *protocol, Direction direction) const
{
    if (protocol == nullptr || *protocol != can::protocol || pcapLinkType != LINKTYPE_CAN_SOCKETCAN)
        return nullptr;

    std::unique_ptr<Packet> dupPkt(packet->dup());
    if (frontOffset > b(0))
        dupPkt->eraseAtFront(frontOffset);
    if (backOffset > b(0))
        dupPkt->eraseAtBack(backOffset);

    const auto& hdr = dupPkt->peekAtFront<CanFrameHeader>();
    CanFrameFormat fmt = hdr->getFrameFormat();

    auto rawBytes = dupPkt->peekDataAsBytes()->getBytes();
    dupPkt.reset();

    size_t targetSize = rawBytes.size();
    if (fmt == CAN_CBFF || fmt == CAN_CEFF)
        targetSize = 16; // struct can_frame (8 B header + 8 B data)
    else if (fmt == CAN_FBFF || fmt == CAN_FEFF)
        targetSize = 72; // struct canfd_frame (8 B header + 64 B data)
    // CAN XL: 12 B header + payloadLength B (no fixed padding required)

    if (rawBytes.size() < targetSize)
        rawBytes.resize(targetSize, 0);

    auto outPacket = new Packet(packet->getName(), makeShared<BytesChunk>(rawBytes));
    outPacket->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&can::protocol);
    return outPacket;
}

} // namespace can
} // namespace inet
