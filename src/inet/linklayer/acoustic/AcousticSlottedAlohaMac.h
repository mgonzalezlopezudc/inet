// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICSLOTTEDALOHAMAC_H
#define __INET_ACOUSTICSLOTTEDALOHAMAC_H

#include "inet/linklayer/acking/AckingMac.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Contends at common slot boundaries using the no-ACK AckingMac frame format. The model assumes an
 * ideal shared epoch.
 */
class INET_API AcousticSlottedAlohaMac : public AckingMac
{
  protected:
    simtime_t epoch;
    simtime_t slotDuration;
    simtime_t guard;
    double probability = 1;
    int64_t lastSlot = -1;
    int64_t scheduledSlot = -1;
    bool acquiring = false;
    bool transmitting = false;
    bool stopping = false;
    cMessage *accessTimer = nullptr;

    virtual void initialize(int stage) override;
    virtual void handleUpperPacket(Packet *packet) override;
    virtual void handleSelfMessage(cMessage *message) override;
    virtual void receiveSignal(cComponent *source, simsignal_t signalID, intval_t value, cObject *details) override;
    virtual void handleCanPullPacketChanged(const cGate *gate) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void scheduleAccess();

  public:
    virtual ~AcousticSlottedAlohaMac();
};

} // namespace inet

#endif
