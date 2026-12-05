//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/common/CanProtocolDissector.h"

#include "inet/common/Protocol.h"
#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanProtocol.h"

namespace inet {
namespace can {

Register_Protocol_Dissector(&can::protocol, CanProtocolDissector);

void CanProtocolDissector::dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const
{
    const auto& header = packet->popAtFront<CanFrameHeader>();
    callback.startProtocolDataUnit(&can::protocol);
    callback.visitChunk(header, &can::protocol);
    if (packet->getDataLength() > b(0))
        callback.dissectPacket(packet, &Protocol::unknown);
    callback.endProtocolDataUnit(&can::protocol);
}

} // namespace can
} // namespace inet
