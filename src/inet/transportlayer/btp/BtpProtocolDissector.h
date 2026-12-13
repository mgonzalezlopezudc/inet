//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BTPPROTOCOLDISSECTOR_H
#define __INET_BTPPROTOCOLDISSECTOR_H

#include "inet/common/packet/dissector/ProtocolDissector.h"

namespace inet {

/**
 * Protocol dissector for ETSI Basic Transport Protocol (BTP-A and BTP-B) packets.
 */
class INET_API BtpProtocolDissector : public ProtocolDissector
{
  public:
    /**
     * Dissects a BTP-A or BTP-B header and dispatches the upper-layer facilities payload.
     *
     * @param packet Packet being dissected.
     * @param protocol BTP protocol variant (btpA or btpB).
     * @param callback Dissector visitor callback.
     */
    virtual void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override;
};

} // namespace inet

#endif
