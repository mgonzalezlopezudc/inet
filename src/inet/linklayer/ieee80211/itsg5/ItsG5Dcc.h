//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5DCC_H
#define __INET_ITSG5DCC_H

#include <deque>
#include <limits>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/ieee80211/mac/contract/IDataTransmissionAdmission.h"

namespace inet::ieee80211 {

class INET_API ItsG5Dcc : public SimpleModule, public IDataTransmissionAdmission, public cListener
{
  protected:
    opp_component_ptr<cModule> radio;
    opp_component_ptr<cModule> localBusyRatio;
    opp_component_ptr<cModule> globalBusyRatio;
    std::deque<DataTransmissionInterval> airtimeHistory;
    double localRatio = std::numeric_limits<double>::quiet_NaN();
    double globalRatio = std::numeric_limits<double>::quiet_NaN();
    simtime_t lastDataAirtime;
    simtime_t lastDataEnd;
    const simtime_t airtimeWindow = SimTime(1);
    const simtime_t airtimeBudget = SimTime(30, SIMTIME_MS);
    const simtime_t dataAirtimeLimit = SimTime(4, SIMTIME_MS);

    static simsignal_t airtimeBudgetOverrunSignal;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, double value, cObject *details) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;
    simtime_t getOccupiedAirtimeSince(simtime_t start) const;
    simtime_t getOffTime() const;

  public:
    static const simsignal_t effectiveChannelBusyRatioSignal;

    virtual ~ItsG5Dcc();
    double getEffectiveChannelBusyRatio() const { return std::isfinite(globalRatio) ? globalRatio : localRatio; }
    virtual bool isAvailable() const override { return std::isfinite(getEffectiveChannelBusyRatio()); }
    virtual bool canEverAdmit(const DataTransmissionExchange& exchange) const override;
    virtual simtime_t getEarliestStart(const DataTransmissionExchange& exchange, simtime_t now) const override;
};

} // namespace inet::ieee80211

#endif
