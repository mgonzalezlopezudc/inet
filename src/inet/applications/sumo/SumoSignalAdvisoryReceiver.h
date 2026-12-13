//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSIGNALADVISORYRECEIVER_H
#define __INET_SUMOSIGNALADVISORYRECEIVER_H

#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/sumo/SumoMobility.h"

namespace inet {

/**
 * Vehicle UDP sink application that acts on received SumoSignalAdvisory messages.
 *
 * Validates advisory freshness and signal approach geometry for the vehicle's
 * upcoming traffic light, requests `advisorySpeed` when the vehicle can clear
 * the green phase in time, and releases speed control after `holdTime` or stop.
 */
class INET_API SumoSignalAdvisoryReceiver : public UdpSink
{
  protected:
    ModuleRefByPar<SumoMobility> mobility; ///< Reference to the local vehicle's SumoMobility module.
    cMessage *releaseTimer = nullptr; ///< Self-message scheduled to release the temporary speed override.
    double advisorySpeed = 0; ///< Target speed in m/s requested while an advisory override is active.
    simtime_t maximumAge; ///< Maximum allowed age of an incoming advisory relative to simulation time.
    simtime_t holdTime; ///< Duration for which the advisory speed override is held before releasing.

    /**
     * Initializes UDP sink state, validates advisory parameters, and allocates `releaseTimer`.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Evaluates an incoming SumoSignalAdvisory packet and triggers a temporary speed override when applicable.
     *
     * @param packet Received UDP packet.
     */
    virtual void processPacket(Packet *packet) override;

    /**
     * Handles `releaseTimer` expirations while up, delegating other messages to UdpSink.
     *
     * @param message Incoming message or self-timer.
     */
    virtual void handleMessageWhenUp(cMessage *message) override;

    /**
     * Cancels any active advisory speed override before stopping the UDP sink.
     */
    virtual void processStop() override;

    /**
     * Cancels any active advisory speed override on graceful node stop.
     *
     * @param operation Lifecycle stop operation context.
     */
    virtual void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Cancels any active advisory speed override on node crash.
     *
     * @param operation Lifecycle crash operation context.
     */
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

    /**
     * Returns speed control to SUMO if the bound vehicle still has a live sample.
     */
    void releaseOverride();

    /**
     * Cancels a pending `releaseTimer` and releases any active speed override.
     */
    void cancelOverride();

  public:
    /**
     * Cancels and deletes the internal `releaseTimer` self-message.
     */
    virtual ~SumoSignalAdvisoryReceiver() override;
};

} // namespace inet

#endif
