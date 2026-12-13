// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISPROTOCOLDISSECTOR_H
#define __INET_AISPROTOCOLDISSECTOR_H

#include "inet/common/packet/dissector/ProtocolDissector.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Exposes the decoded AIS message inside a VHF frame to packet inspection tools.
 */
class INET_API AisProtocolDissector : public ProtocolDissector
{
  public:
    virtual void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override;
};

} // namespace inet::ais

#endif
