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

/**
 * Implements Decentralized Congestion Control (DCC) transmit-gate admission for ITS-G5.
 *
 * Enforces ETSI EN 303 797 channel-occupancy limits (1-second sliding airtime
 * window, 30 ms airtime budget, 4 ms per-exchange data limit) and off-time
 * spacing driven by the effective channel busy ratio.
 */
class INET_API ItsG5Dcc : public SimpleModule, public IDataTransmissionAdmission, public cListener
{
  protected:
    opp_component_ptr<cModule> radio; ///< Radio module monitored for completed transmissions.
    opp_component_ptr<cModule> localBusyRatio; ///< Module supplying the local channel busy ratio signal.
    opp_component_ptr<cModule> globalBusyRatio; ///< Optional module supplying the global channel busy ratio signal.
    std::deque<DataTransmissionInterval> airtimeHistory; ///< Sliding window of recent transmit airtime intervals.
    double localRatio = std::numeric_limits<double>::quiet_NaN(); ///< Latest local channel busy ratio in [0, 1] or NaN.
    double globalRatio = std::numeric_limits<double>::quiet_NaN(); ///< Latest global channel busy ratio in [0, 1] or NaN.
    simtime_t lastDataAirtime; ///< Total airtime of the most recent data transmission (including repetitions).
    simtime_t lastDataEnd; ///< End timestamp of the most recent transmitted data frame.
    const simtime_t airtimeWindow = SimTime(1); ///< Sliding airtime observation window (1 s).
    const simtime_t airtimeBudget = SimTime(30, SIMTIME_MS); ///< Maximum permitted transmit airtime per window (30 ms).
    const simtime_t dataAirtimeLimit = SimTime(4, SIMTIME_MS); ///< Maximum data airtime per single exchange (4 ms).

    static simsignal_t airtimeBudgetOverrunSignal; ///< Emitted when a non-data transmission causes window airtime to exceed the budget.

    /**
     * Returns the number of initialization stages required by this module.
     *
     * @return Total number of INET initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Subscribes to radio transmission events and local/global busy-ratio signals.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Updates the local or global channel busy ratio and notifies admission listeners.
     *
     * @param source Component emitting the busy-ratio signal.
     * @param signal Signal identifier.
     * @param value Updated busy ratio in [0, 1] or NaN if unavailable.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, double value, cObject *details) override;

    /**
     * Records a completed radio transmission in the sliding airtime history.
     *
     * @param source Component emitting the transmission-ended signal.
     * @param signal Signal identifier.
     * @param value Completed Ieee80211Transmission object.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;

    /**
     * Computes total local transmit airtime recorded since the given time.
     *
     * @param start Start timestamp of the interval to sum over.
     * @return Accumulated occupied airtime from @p start until the latest recorded end.
     */
    simtime_t getOccupiedAirtimeSince(simtime_t start) const;

    /**
     * Computes the required post-transmission off-time from the effective busy ratio.
     *
     * @return Off-time duration clamped between 25 ms and 1 s.
     */
    simtime_t getOffTime() const;

  public:
    static const simsignal_t effectiveChannelBusyRatioSignal; ///< Emitted whenever the effective channel busy ratio changes.

    /**
     * Unsubscribes from radio and busy-ratio signals.
     */
    virtual ~ItsG5Dcc();

    /**
     * Returns the effective channel busy ratio (global if finite, otherwise local).
     *
     * @return Effective channel busy ratio, or NaN if no measurement is available.
     */
    double getEffectiveChannelBusyRatio() const { return std::isfinite(globalRatio) ? globalRatio : localRatio; }

    /** Returns the latest local measurement, or NaN before the first sample. */
    double getLocalChannelBusyRatio() const { return localRatio; }

    /**
     * Returns whether a finite channel busy ratio measurement is available for admission.
     *
     * @return True if the effective channel busy ratio is finite.
     */
    virtual bool isAvailable() const override { return std::isfinite(getEffectiveChannelBusyRatio()); }

    /**
     * Checks whether a proposed frame exchange satisfies static per-exchange and budget limits.
     *
     * @param exchange Proposed transmission exchange description.
     * @return True if the exchange can ever be admitted under DCC limits.
     */
    virtual bool canEverAdmit(const DataTransmissionExchange& exchange) const override;

    /**
     * Computes the earliest simulation time at which the proposed exchange may start.
     *
     * @param exchange Proposed transmission exchange intervals.
     * @param now Current simulation time.
     * @return Earliest admissible start time, or SimTime::getMaxTime() if unavailable.
     */
    virtual simtime_t getEarliestStart(const DataTransmissionExchange& exchange, simtime_t now) const override;
};

} // namespace inet::ieee80211

#endif
