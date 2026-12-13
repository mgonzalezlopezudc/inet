//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANPROTOCOLDISSECTOR_H
#define __INET_CANPROTOCOLDISSECTOR_H

#include "inet/common/packet/dissector/ProtocolDissector.h"

namespace inet {
namespace can {

/**
 * Dissects Controller Area Network (CAN) link-layer packets for inspection.
 *
 * Separates an optional leading CanFrameHeader chunk (when encapsulated) from
 * the remaining payload bytes and reports them to the dissector callback under
 * `inet::can::protocol`.
 */
class INET_API CanProtocolDissector : public ProtocolDissector
{
  public:
    /**
     * Dissects a CAN packet into its header and payload chunks.
     *
     * @param packet Packet to dissect.
     * @param protocol Protocol associated with the packet.
     * @param callback Dissector callback receiving visited chunks and PDU boundaries.
     */
    virtual void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override;
};

} // namespace can
} // namespace inet

#endif
