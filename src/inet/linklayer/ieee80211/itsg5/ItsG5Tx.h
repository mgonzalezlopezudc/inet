//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5TX_H
#define __INET_ITSG5TX_H

#include "inet/linklayer/ieee80211/mac/Tx.h"
#include "inet/linklayer/ieee80211/mac/contract/IDataTransmissionRepetition.h"

namespace inet::ieee80211 {

class INET_API ItsG5Tx : public Tx, public IDataTransmissionRepetition
{
  private:
    int repetitionsRemaining = 0;
    simtime_t repeatSpacing;

  public:
    using Tx::transmitFrame;
    virtual void transmitFrame(Packet *packet, const Ptr<const Ieee80211MacHeader>& header, simtime_t ifs,
            bool updateLocalNav, ITx::ICallback *callback) override;
    virtual int getDataRepetitionCount(const Packet *packet) const override;
    virtual void radioTransmissionFinished() override;
};

} // namespace inet::ieee80211

#endif
