// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICTDMAMAC_H
#define __INET_ACOUSTICTDMAMAC_H

#include "inet/linklayer/acking/AckingMac.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Restricts transmission to a fixed slot in each cycle. Peers must agree on the epoch, slot
 * duration and cycle size.
 */
class INET_API AcousticTdmaMac : public AckingMac
{
  protected:
    simtime_t epoch;
    simtime_t slotDuration;
    simtime_t guard;
    int64_t slots = 1;
    int64_t slot = 0;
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
    virtual ~AcousticTdmaMac();
};

} // namespace inet

#endif
