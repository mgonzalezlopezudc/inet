//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ISOTPPROTOCOLDISSECTOR_H
#define __INET_ISOTPPROTOCOLDISSECTOR_H

#include "inet/common/packet/dissector/ProtocolDissector.h"

namespace inet {
namespace isotp {

/**
 * Dissects ISO 15765-2 (ISO-TP) packets into their PCI header and SDU payload
 * chunks for inspection.
 */
class INET_API IsoTpProtocolDissector : public ProtocolDissector
{
  public:
    /**
     * Dissects an ISO-TP packet into its leading IsoTpHeader and any trailing
     * payload chunk under `inet::isotp::protocol`.
     *
     * @param packet Packet to dissect.
     * @param protocol Protocol associated with the packet.
     * @param callback Dissector callback receiving visited chunks and PDU boundaries.
     */
    virtual void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override;
};

} // namespace isotp
} // namespace inet

#endif
