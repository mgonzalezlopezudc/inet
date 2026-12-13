//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5LOCALBUSYRATIO_H
#define __INET_ITSG5LOCALBUSYRATIO_H

#include <deque>

#include "inet/common/SimpleModule.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Radio.h"

namespace inet::ieee80211 {

/**
 * Measures the local ITS-G5 Channel Busy Ratio (CBR) from scalar signal arrivals.
 *
 * Implements ETSI EN 303 797 profile-1 channel measurement over 100 ms windows
 * by tracking IEEE 802.11 arrivals exceeding the -85 dBm power threshold on
 * the configured 10 MHz channel.
 */
class INET_API ItsG5LocalBusyRatio : public SimpleModule, public cListener
{
  public:
    static simsignal_t localChannelBusyRatioSignal; ///< Emitted at each 100 ms window end (or NaN when radio is off/asleep).

  protected:
    /**
     * Coalesced interval during which the channel received power exceeds the busy threshold.
     */
    struct BusyInterval
    {
        simtime_t start; ///< Interval start time.
        simtime_t end;   ///< Interval end time.
    };

    opp_component_ptr<physicallayer::Ieee80211Radio> radio; ///< Observed IEEE 802.11 radio module.
    opp_component_ptr<cModule> medium; ///< Scalar radio medium monitored for signal arrivals.
    std::deque<BusyInterval> busyIntervals; ///< Coalesced busy intervals exceeding the -85 dBm threshold.
    const simtime_t measurementPeriod = SimTime(100, SIMTIME_MS); ///< CBR measurement window duration (100 ms).
    cMessage *windowTimer = nullptr; ///< Self-message marking the end of each 100 ms CBR measurement window.
    simtime_t windowStart; ///< Start timestamp of the active CBR measurement window.
    Hz centerFrequency = Hz(NaN); ///< Configured center frequency of the monitored 10 MHz channel.

    /**
     * Returns the number of initialization stages required by this module.
     *
     * @return Total number of INET initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Validates scalar medium constraints and subscribes to radio and medium signals.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Computes and emits the local channel busy ratio when the window timer expires.
     *
     * @param message Self-message marking the end of a measurement window.
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Responds to radio mode changes by starting or suspending window measurements.
     *
     * @param source Component emitting the signal.
     * @param signal Signal identifier.
     * @param value New radio mode value.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;

    /**
     * Records a qualifying signal arrival whose received power exceeds the busy threshold.
     *
     * @param source Component emitting the signal.
     * @param signal Signal identifier.
     * @param value Incoming IReception object.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *value, cObject *details) override;

    /**
     * Starts or stops the periodic measurement window according to the current radio mode.
     */
    void updateObservation();

    /**
     * Removes coalesced busy intervals that end at or before the specified time.
     *
     * @param time Cutoff timestamp.
     */
    void discardIntervalsEndingBy(simtime_t time);

  public:
    /**
     * Unsubscribes from radio/medium signals and deletes the measurement timer.
     */
    virtual ~ItsG5LocalBusyRatio();
};

} // namespace inet::ieee80211

#endif
