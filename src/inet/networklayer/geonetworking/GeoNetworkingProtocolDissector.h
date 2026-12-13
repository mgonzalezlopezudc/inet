//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGPROTOCOLDISSECTOR_H
#define __INET_GEONETWORKINGPROTOCOLDISSECTOR_H

#include "inet/common/packet/dissector/ProtocolDissector.h"

namespace inet {

/**
 * Protocol dissector for ETSI GeoNetworking PDUs (Basic, Common, and extended headers).
 */
class INET_API GeoNetworkingProtocolDissector : public ProtocolDissector
{
  public:
    /**
     * Dissects a GeoNetworking packet into its header chunks and dispatches the inner payload protocol.
     *
     * @param packet Packet being dissected.
     * @param protocol GeoNetworking protocol descriptor.
     * @param callback Dissector visitor callback.
     */
    virtual void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override;
};

} // namespace inet

#endif
