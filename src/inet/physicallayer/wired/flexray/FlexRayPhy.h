//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYPHY_H
#define __INET_FLEXRAYPHY_H

#include <map>
#include <memory>

#include "inet/clock/contract/IClock.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/common/lifecycle/OperationalBase.h"
#include "inet/physicallayer/wired/flexray/FlexRayWakeupDetector.h"
#include "inet/physicallayer/wired/flexray/FlexRayWireSignal.h"

namespace inet::flexray {

class INET_API FlexRayPhy : public OperationalBase
{
  protected:
    struct Reception {
        std::unique_ptr<FlexRayWireSignal> signal;
        simtime_t start;
        simtime_t end;
        simtime_t referenceTime;
        clocktime_t reference;
        bool corrupted = false;
        bool lost = false;
        bool referenceReported = false;
        bool headerReported = false;
    };

    ModuleRefByPar<IClock> clock;
    simsignal_t wireTransmissionStartedSignal;
    simsignal_t wireTransmissionEndedSignal;
    simsignal_t wireReceptionStartedSignal;
    simsignal_t wireReceptionUpdatedSignal;
    simsignal_t frameTransmissionStartedSignal;
    simsignal_t channelIdleSignal;
    simsignal_t remoteWakeupSignal;
    cMessage *wireTimer = nullptr;
    cMessage *txEndTimer = nullptr;
    cMessage *frameSentTimer = nullptr;
    cMessage *idleTimer = nullptr;
    cMessage *patternTimer = nullptr;
    cMessage *collisionTimer = nullptr;
    std::map<long, Reception> receptions;
    std::unique_ptr<Packet> sentFrame;
    long transmissionId = -1;
    int ignoreAfterTx = 0;
    simtime_t blindUntil;
    simtime_t lowStart;
    clocktime_t pulseLowClockStart;
    simtime_t thresholdTime;
    bool active = false;
    bool thresholdReported = false;
    bool drivenLow = false;
    bool driverEnabled = true;
    bool remoteWakeupLatched = false;
    bool monitorCollision = false;
    bool pulseLow = false;
    int casRxLowMax = 97;
    FlexRayWakeupDetector wakeupDetector;

    void initialize(int stage) override;
    bool isInitializeStage(int stage) const override;
    bool isModuleStartStage(int stage) const override;
    bool isModuleStopStage(int stage) const override;
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void handleMessageWhenUp(cMessage *message) override;
    void handleMessageWhenDown(cMessage *message) override;

    void startTransmission(FlexRayPhyCommand& command);
    void endTransmission(bool shorten);
    void receiveWire(FlexRayWireSignal *signal);
    void examineWire();
    void completeReception(Reception& reception);
    void scheduleIdle(simtime_t start);
    void clearChannel();
    void notify(FlexRayPhyEvent::Kind kind, simtime_t start, clocktime_t reference = CLOCKTIME_ZERO, Packet *packet = nullptr, const char *reason = nullptr);
    simtime_t afterMicroticks(int ticks) const;
    simtime_t atBit(const Reception& reception, int bit) const;
    simtime_t atReferenceStrobe(const Reception& reception) const;
    bool getFrameLevel(const Reception& reception, simtime_t& next) const;
    void observeLowPulse(bool low, bool frameActive);
    void observeWakeup(FlexRayWakeupDetector::Activity activity);
    void reportWakeup();

  public:
    ~FlexRayPhy();
    static void encodeFrame(FlexRayWireSignal& signal, const std::vector<uint8_t>& bytes, int tssBits, bool dynamic);
};

} // namespace inet::flexray

#endif
