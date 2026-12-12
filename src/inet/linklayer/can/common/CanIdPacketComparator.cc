//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/common/CanIdPacketComparator.h"

#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/queueing/function/PacketComparatorFunction.h"

namespace inet {
namespace can {

namespace {

CanArbitrationKey extractArbitrationKey(const Packet *packet)
{
    if (auto req = packet->findTag<CanReq>())
        return CanArbitrationKey::fromTag(*req);
    if (packet->getDataLength() >= B(8)) {
        if (auto header = packet->peekAtFront<CanFrameHeader>(b(-1), Chunk::PF_ALLOW_NULLPTR))
            return CanArbitrationKey::fromHeader(*header);
    }
    throw cRuntimeError("CanIdPacketComparator requires either a CanReq tag or a CanFrameHeader on packet '%s'", packet->getName());
}

} // namespace

int compareCanPackets(Packet *packet1, Packet *packet2)
{
    return CanBitTiming::compareArbitrationPriority(
        extractArbitrationKey(packet1),
        extractArbitrationKey(packet2));
}

Register_Packet_Comparator_Function(CanIdPacketComparator, compareCanPackets);

} // namespace can
} // namespace inet
