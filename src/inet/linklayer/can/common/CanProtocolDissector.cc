//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/common/CanProtocolDissector.h"

#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanProtocol.h"
#include "inet/linklayer/can/common/CanTag_m.h"

namespace inet {
namespace can {

Register_Protocol_Dissector(&can::protocol, CanProtocolDissector);

void CanProtocolDissector::dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const
{
    callback.startProtocolDataUnit(&can::protocol);
    bool hasHeader = packet->getDataLength() > b(0) &&
        ((packet->findTag<CanInd>() == nullptr && packet->findTag<CanReq>() == nullptr) ||
         dynamicPtrCast<const CanFrameHeader>(packet->peekAtFront<Chunk>()) != nullptr);
    if (hasHeader) {
        const auto& header = packet->popAtFront<CanFrameHeader>();
        callback.visitChunk(header, &can::protocol);
    }
    if (packet->getDataLength() > b(0))
        callback.visitChunk(packet->popAtFront(packet->getDataLength()), &can::protocol);
    callback.endProtocolDataUnit(&can::protocol);
}

} // namespace can
} // namespace inet
