//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5MAC_H
#define __INET_ITSG5MAC_H

#include <map>
#include <tuple>

#include "inet/linklayer/ieee80211/mac/Ieee80211Mac.h"

namespace inet::ieee80211 {

class INET_API ItsG5Mac : public Ieee80211Mac
{
  private:
    using RepetitionKey = std::tuple<MacAddress, MacAddress, unsigned int, unsigned int, int>;

    struct Reception
    {
        simtime_t firstStart;
        simtime_t cadence;
        simtime_t lastEnd;
    };

    std::map<RepetitionKey, Reception> repetitions;

    bool isRepetition(const Packet *packet);

  protected:
    using Ieee80211Mac::receiveSignal;
    virtual void initialize(int stage) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, intval_t value, cObject *details) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

  public:
    virtual void sendUpFrame(Packet *packet) override;
};

} // namespace inet::ieee80211

#endif
