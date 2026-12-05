//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5LOCALBUSYRATIO_H
#define __INET_ITSG5LOCALBUSYRATIO_H

#include <deque>

#include "inet/common/SimpleModule.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Radio.h"

namespace inet::ieee80211 {

class INET_API ItsG5LocalBusyRatio : public SimpleModule, public cListener
{
  public:
    static simsignal_t localChannelBusyRatioSignal;

  protected:
    struct BusyInterval
    {
        simtime_t start;
        simtime_t end;
    };

    opp_component_ptr<physicallayer::Ieee80211Radio> radio;
    opp_component_ptr<cModule> medium;
    std::deque<BusyInterval> busyIntervals;
    const simtime_t measurementPeriod = SimTime(100, SIMTIME_MS);
    cMessage *windowTimer = nullptr;
    simtime_t windowStart;
    Hz centerFrequency = Hz(NaN);

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    void updateObservation();
    void discardIntervalsEndingBy(simtime_t time);

  public:
    virtual ~ItsG5LocalBusyRatio();
};

} // namespace inet::ieee80211

#endif
