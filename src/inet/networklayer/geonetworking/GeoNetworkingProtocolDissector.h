//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGPROTOCOLDISSECTOR_H
#define __INET_GEONETWORKINGPROTOCOLDISSECTOR_H

#include "inet/common/packet/dissector/ProtocolDissector.h"

namespace inet {

class INET_API GeoNetworkingProtocolDissector : public ProtocolDissector
{
  public:
    virtual void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override;
};

} // namespace inet

#endif
