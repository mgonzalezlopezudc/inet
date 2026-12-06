//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYCONTROLLER_H
#define __INET_FLEXRAYCONTROLLER_H

#include <memory>

#include "inet/clock/contract/IClock.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/common/lifecycle/OperationalBase.h"
#include "inet/linklayer/flexray/FlexRayClusterConfiguration.h"
#include "inet/physicallayer/wired/flexray/FlexRayWireSignal.h"

namespace inet::flexray {

class FlexRayTestSupport;

class INET_API FlexRayController : public OperationalBase
{
    friend class FlexRayTestSupport;

  protected:
    struct TransmitBuffer {
        const FlexRayTransmitConfiguration *configuration;
        Ptr<const Chunk> payload;
        uint64_t version = 0;
        bool valid = false;
    };

    struct Slot {
        TransmitBuffer *selected = nullptr;
        uint64_t version = 0;
        std::unique_ptr<Packet> outgoing;
        std::unique_ptr<Packet> incoming;
        clocktime_t reference;
        bool elementOpen = false;
        bool waitForIdle = false;
        bool contentError = false;
        bool frameSent = false;
    };

    enum Boundary { CYCLE_START, STATIC_ACTION, STATIC_END };
    ModuleRefByPar<IClock> clock;
    ModuleRefByPar<FlexRayClusterConfiguration> configuration;
    const FlexRayCycleConfiguration *cycle = nullptr;
    const FlexRayNodeConfiguration *node = nullptr;
    std::map<FlexRayBufferKey, TransmitBuffer> buffers;
    std::array<Slot, 2> slots;
    ClockEvent *boundaryTimer = nullptr;
    clocktime_t cycleStart;
    simtime_t staticSlotStart;
    int cycleCount = 0;
    int staticSlot = 0;
    bool running = false;

    simsignal_t cycleStartedSignal;
    simsignal_t staticSlotStartedSignal;
    simsignal_t frameAssembledSignal;
    simsignal_t frameRejectedSignal;
    simsignal_t hostWriteRejectedSignal;
    simsignal_t frameSentSignal;

    void initialize(int stage) override;
    bool isInitializeStage(int stage) const override;
    bool isModuleStartStage(int stage) const override;
    bool isModuleStopStage(int stage) const override;
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void handleMessageWhenUp(cMessage *message) override;
    void handleMessageWhenDown(cMessage *message) override;

    void clearController();
    void updateBuffer(Packet& packet);
    void startAtEpoch(int count, clocktime_t epoch);
    void scheduleBoundary(Boundary boundary, int macrotick);
    clocktime_t timeAtMacrotick(int macrotick) const;
    void handleBoundary();
    void beginStaticSlot();
    void endStaticSlot();
    void assembleFrame(int channel, int slotId);
    void transmitFrame(int channel, bool dynamic);
    void handlePhyEvent(int channel, FlexRayPhyEvent& event);
    void receiveFrame(int channel, FlexRayPhyEvent& event);
    void deliverFrame(int channel, Packet& packet);
    void commitTransmission(Slot& slot);

  public:
    ~FlexRayController();
};

} // namespace inet::flexray

#endif
