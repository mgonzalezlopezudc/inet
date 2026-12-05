//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5RADIOENVIRONMENTMEASUREMENT_H
#define __INET_ITSG5RADIOENVIRONMENTMEASUREMENT_H

#include "inet/common/SimpleModule.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Radio.h"

namespace inet::ieee80211 {

class INET_API ItsG5RadioEnvironmentMeasurement : public SimpleModule, public cListener
{
  private:
    static simsignal_t channelBusyPercentageSignal;
    const simtime_t measurementPeriod = SimTime(100, SIMTIME_MS);
    opp_component_ptr<physicallayer::Ieee80211Radio> radio;
    cMessage *windowTimer = nullptr;
    simtime_t lastUpdate;
    simtime_t busyTime;
    bool busy = false;

    void updateObservation();
    void accumulateBusyTime();

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, intval_t value, cObject *details) override;

  public:
    virtual ~ItsG5RadioEnvironmentMeasurement();
};

} // namespace inet::ieee80211

#endif
