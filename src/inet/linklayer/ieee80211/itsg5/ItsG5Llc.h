//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5LLC_H
#define __INET_ITSG5LLC_H

#include "inet/linklayer/ieee80211/llc/IIeee80211LlcProtocolSelector.h"
#include "inet/linklayer/ieee80211/llc/Ieee80211LlcLpd.h"

namespace inet::ieee80211 {

/**
 * ITS-G5 Logical Link Control module supporting legacy LPD and NGV EPD encapsulation.
 *
 * Selects IEEE 802.2 LLC/LPD for legacy non-NGV 10 MHz transmissions and
 * IEEE 802 EtherType Protocol Discrimination (EPD) for IEEE 802.11bd NGV frames,
 * and normalizes repetition counts on multicast legacy frames.
 */
class INET_API ItsG5Llc : public Ieee80211LlcLpd, public IIeee80211LlcProtocolSelector
{
  protected:
    /**
     * Encapsulates an outgoing upper-layer packet using LPD or EPD according to transmission format.
     *
     * @param packet Outgoing packet to encapsulate.
     */
    virtual void encapsulate(Packet *packet) override;

    /**
     * Decapsulates an incoming link-layer packet according to its detected PHY mode.
     *
     * @param packet Incoming packet to decapsulate.
     */
    virtual void decapsulate(Packet *packet) override;

  public:
    /**
     * Returns the LLC protocol (IEEE 802 EPD or IEEE 802.2 LLC) associated with a received packet.
     *
     * @param packet Received packet carrying PHY mode indication tags.
     * @return Pointer to the matching Protocol descriptor.
     */
    virtual const Protocol *getProtocolForPacket(const Packet& packet) const override;
};

} // namespace inet::ieee80211

#endif
