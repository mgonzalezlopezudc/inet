//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IIEEE80211LLCPROTOCOLSELECTOR_H
#define __INET_IIEEE80211LLCPROTOCOLSELECTOR_H

#include "inet/common/Protocol.h"

namespace inet {

class Packet;

namespace ieee80211 {

// Optional interface for LLC implementations that receive more than one encapsulation.
class INET_API IIeee80211LlcProtocolSelector
{
  public:
    virtual ~IIeee80211LlcProtocolSelector() = default;

    // Identify the data payload's LLC protocol after the MAC removes its header.
    virtual const Protocol *getProtocolForPacket(const Packet& packet) const = 0;
};

} // namespace ieee80211
} // namespace inet

#endif
