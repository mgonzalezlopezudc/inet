//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5MAC_H
#define __INET_ITSG5MAC_H

#include <map>
#include <tuple>

#include "inet/linklayer/ieee80211/mac/Ieee80211Mac.h"

namespace inet::ieee80211 {

/**
 * ITS-G5 MAC layer extending Ieee80211Mac with duplicate-repetition suppression.
 *
 * Tracks IEEE 802.11bd / ITS-G5 multicast non-NGV frame repetitions identified
 * by their SIFS-spaced repetition cadence and suppresses redundant copies before
 * forwarding them to the upper layer.
 */
class INET_API ItsG5Mac : public Ieee80211Mac
{
  private:
    /**
     * Key identifying a repeated multicast frame stream:
     * (transmitter address, receiver address, sequence number, fragment number, TID or -1).
     */
    using RepetitionKey = std::tuple<MacAddress, MacAddress, unsigned int, unsigned int, int>;

    /**
     * Timing state of an observed initial frame used to match subsequent repetitions.
     */
    struct Reception
    {
        simtime_t firstStart; ///< Start time of the first decoded copy.
        simtime_t cadence;    ///< Expected start-to-start spacing (PPDU duration plus SIFS).
        simtime_t lastEnd;    ///< Expiration time after which tracked state can be purged.
    };

    std::map<RepetitionKey, Reception> repetitions; ///< Active repetition streams indexed by @ref RepetitionKey.

    /**
     * Checks whether a received frame matches a tracked SIFS-spaced repetition of an earlier copy.
     *
     * Purges expired entries and records newly observed non-NGV multicast repetition candidates.
     *
     * @param packet Received MAC frame packet.
     * @return True if @p packet is a duplicate repetition to suppress, false otherwise.
     */
    bool isRepetition(const Packet *packet);

  protected:
    using Ieee80211Mac::receiveSignal;

    /**
     * Initializes the MAC and subscribes to radio channel-change notifications.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

    /**
     * Clears tracked repetition state when the radio channel changes.
     *
     * @param source Component emitting the signal.
     * @param signalID Signal identifier.
     * @param value Signal integer value.
     * @param details Optional signal details object.
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, intval_t value, cObject *details) override;

    /**
     * Clears repetition tracking state on node stop.
     *
     * @param operation Lifecycle stop operation.
     */
    virtual void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Clears repetition tracking state on node crash.
     *
     * @param operation Lifecycle crash operation.
     */
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

  public:
    /**
     * Passes a received frame to the upper layer unless it is a tracked repetition.
     *
     * @param packet Received MAC frame packet.
     */
    virtual void sendUpFrame(Packet *packet) override;
};

} // namespace inet::ieee80211

#endif
