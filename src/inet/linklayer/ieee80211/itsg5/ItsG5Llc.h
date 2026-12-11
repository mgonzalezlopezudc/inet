//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5LLC_H
#define __INET_ITSG5LLC_H

#include "inet/linklayer/ieee80211/llc/IIeee80211LlcProtocolSelector.h"
#include "inet/linklayer/ieee80211/llc/Ieee80211LlcLpd.h"

namespace inet::ieee80211 {

class INET_API ItsG5Llc : public Ieee80211LlcLpd, public IIeee80211LlcProtocolSelector
{
  protected:
    virtual void encapsulate(Packet *packet) override;
    virtual void decapsulate(Packet *packet) override;

  public:
    virtual const Protocol *getProtocolForPacket(const Packet& packet) const override;
};

} // namespace inet::ieee80211

#endif
