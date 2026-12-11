//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5RATESELECTION_H
#define __INET_ITSG5RATESELECTION_H

#include "inet/linklayer/ieee80211/mac/rateselection/QosRateSelection.h"

namespace inet::ieee80211 {

class INET_API ItsG5RateSelection : public QosRateSelection
{
  private:
    const physicallayer::IIeee80211Mode *legacyDataMode = nullptr;

  protected:
    virtual void initialize(int stage) override;

  public:
    virtual const physicallayer::IIeee80211Mode *computeRtsFrameMode(Packet *packet, const Ptr<const Ieee80211RtsFrame>& rtsFrame,
            const Packet *protectedPacket, TxopProcedure *txopProcedure) override;
    virtual const physicallayer::IIeee80211Mode *computeMode(Packet *packet, const Ptr<const Ieee80211MacHeader>& header, TxopProcedure *txop) override;
};

} // namespace inet::ieee80211

#endif
