//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5RADIOENVIRONMENTMEASUREMENT_H
#define __INET_ITSG5RADIOENVIRONMENTMEASUREMENT_H

#include "inet/common/SimpleModule.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Radio.h"

namespace inet::ieee80211 {

/**
 * Measures channel busy percentage and local channel busy ratio from radio state transitions.
 *
 * Samples the connected Ieee80211Radio transmission and reception states over
 * 100 ms intervals in accordance with IEEE Std 802.11-2024 clauses 6.5.27 and 31.6.
 */
class INET_API ItsG5RadioEnvironmentMeasurement : public SimpleModule, public cListener
{
  private:
    static simsignal_t channelBusyPercentageSignal; ///< Emitted at each 100 ms window end with the integer busy percentage.
    const simtime_t measurementPeriod = SimTime(100, SIMTIME_MS); ///< Observation window duration (100 ms).
    opp_component_ptr<physicallayer::Ieee80211Radio> radio; ///< Observed IEEE 802.11 radio module.
    cMessage *windowTimer = nullptr; ///< Self-message marking the end of each 100 ms measurement window.
    simtime_t lastUpdate; ///< Simulation timestamp of the most recent busy-time accumulation.
    simtime_t busyTime; ///< Accumulated channel busy duration within the active measurement window.
    bool busy = false; ///< Current channel busy state derived from radio TX and RX states.

    /**
     * Updates the measurement window timer and current busy state from the radio's mode and states.
     */
    void updateObservation();

    /**
     * Adds elapsed time since @c lastUpdate to @c busyTime when the channel is busy.
     */
    void accumulateBusyTime();

  protected:
    /**
     * Returns the number of initialization stages required by this module.
     *
     * @return Total number of INET initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Subscribes to radio mode, reception state, and transmission state signals.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Emits the accumulated channel busy percentage and ratio at the end of each 100 ms window.
     *
     * @param message Self-message marking the end of a measurement window.
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Updates accumulated busy time and current busy state on radio state transitions.
     *
     * @param source Component emitting the signal.
     * @param signalID Signal identifier.
     * @param value New state value.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, intval_t value, cObject *details) override;

  public:
    /**
     * Unsubscribes from radio signals and deletes the measurement timer.
     */
    virtual ~ItsG5RadioEnvironmentMeasurement();
};

} // namespace inet::ieee80211

#endif
