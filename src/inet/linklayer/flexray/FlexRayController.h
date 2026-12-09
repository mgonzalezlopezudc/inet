//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYCONTROLLER_H
#define __INET_FLEXRAYCONTROLLER_H

#include <memory>

#include "inet/clock/contract/IClock.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/common/lifecycle/OperationalBase.h"
#include "inet/linklayer/flexray/FlexRayBufferEvent.h"
#include "inet/linklayer/flexray/FlexRayClockCorrection.h"
#include "inet/linklayer/flexray/FlexRayClusterConfiguration.h"
#include "inet/linklayer/flexray/FlexRayCommandReq_m.h"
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
        bool snapshotValid = false;
    };

    struct DynamicChannel {
        int index = 0;
        int id = 0;
        int nextIndex = 0;
        int elementIndex = 0;
        int idleIndex = 0;
        simtime_t start;
        bool occupied = false;
        bool threshold = false;
        bool dts = false;
        bool transmitting = false;
        bool skipSlot = false;
        bool blockNext = false;
    };

    enum Boundary { CYCLE_START, STATIC_ACTION, STATIC_END, DYNAMIC_START, SYMBOL_WINDOW_START, NETWORK_IDLE_START, CYCLE_END };
    enum DynamicBoundary { DYNAMIC_ACTION, DYNAMIC_ADVANCE, DYNAMIC_CUTOFF, DYNAMIC_RESYNC };
    enum State { READY = 0, NORMAL_ACTIVE = 1, NORMAL_PASSIVE = 2, HALT = 3, CONFIG = 4,
        WAKEUP_LISTEN = 5, WAKEUP_SEND = 6, WAKEUP_DETECT = 7,
        COLDSTART_LISTEN = 8, COLDSTART_COLLISION_RESOLUTION = 9, COLDSTART_CONSISTENCY_CHECK = 10,
        COLDSTART_GAP = 11, INTEGRATION_LISTEN = 12, INITIALIZE_SCHEDULE = 13,
        INTEGRATION_COLDSTART_CHECK = 14, COLDSTART_JOIN = 15, INTEGRATION_CONSISTENCY_CHECK = 16 };

    struct StartupCandidate {
        int frameId = 0;
        int evenCycle = 0;
        clocktime_t reference;
    };
    ModuleRefByPar<IClock> clock;
    ModuleRefByPar<FlexRayClusterConfiguration> configuration;
    const FlexRayCycleConfiguration *cycle = nullptr;
    const FlexRayNodeConfiguration *node = nullptr;
    std::map<FlexRayBufferKey, TransmitBuffer> buffers;
    std::array<Slot, 2> slots;
    ClockEvent *boundaryTimer = nullptr;
    std::array<ClockEvent *, 2> dynamicTimers = {};
    std::array<DynamicChannel, 2> dynamicChannels;
    clocktime_t cycleStart;
    simtime_t staticSlotStart;
    int cycleCount = 0;
    int staticSlot = 0;
    bool running = false;
    bool dynamicSegment = false;
    bool synchronize = false;
    State state = CONFIG;
    FlexRayClockCorrection correction;
    FlexRayClockCorrection::Term offsetTerm, rateTerm;
    int appliedRate = 0;
    int missingDoubleCycles = 0;
    int passiveRecoveryPairs = 0;
    ClockEvent *wakeupTimer = nullptr;
    ClockEvent *wakeupNoiseTimer = nullptr;
    std::array<bool, 2> driverAwake = {};
    std::array<bool, 2> channelBusy = {};
    std::array<bool, 2> channelFrameThreshold = {};
    int wakeupChannel = 0;
    int wakeupSymbolsSent = 0;
    ClockEvent *startupTimer = nullptr;
    ClockEvent *startupAuxTimer = nullptr;
    std::array<StartupCandidate, 2> startupCandidates;
    std::array<clocktime_t, 2> startupReference;
    std::map<int, std::array<unsigned, 2>> startupIdentities;
    int startupChannel = -1;
    int startupSourceId = 0;
    int coldstartAttempts = 0;
    int startupCycles = 0;
    int consecutiveStartupPairs = 0;
    bool coldstartInhibited = true;
    bool startupGrid = false;
    bool startupConfirmed = false;

    simsignal_t cycleStartedSignal;
    simsignal_t staticSlotStartedSignal;
    simsignal_t frameAssembledSignal;
    simsignal_t frameRejectedSignal;
    simsignal_t hostWriteRejectedSignal;
    simsignal_t bufferEventSignal;
    simsignal_t frameSentSignal;
    std::array<simsignal_t, 2> dynamicSlotSignals;
    simsignal_t dynamicOverrunSignal;
    simsignal_t symbolWindowStartedSignal;
    simsignal_t networkIdleStartedSignal;
    simsignal_t stateSignal, syncMeasuredSignal, syncOverflowSignal;
    simsignal_t offsetCorrectionSignal, offsetStatusSignal, rateCorrectionSignal, rateStatusSignal;
    simsignal_t wakeupResultSignal, hostCommandRejectedSignal;
    simsignal_t casSentSignal, coldstartAttemptsSignal, startupChannelSignal, startupGridSignal, startupAbortedSignal;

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
    void cancelSchedule();
    void updateBuffer(Packet& packet);
    void startAtEpoch(int count, clocktime_t epoch, bool synchronize = false);
    void scheduleBoundary(Boundary boundary, int macrotick);
    clocktime_t timeAtMacrotick(int macrotick) const;
    void handleBoundary();
    void beginStaticSlot();
    void endStaticSlot();
    void assembleFrame(int channel, int slotId);
    void transmitFrame(int channel, bool dynamic, clocktime_t stopTime = CLOCKTIME_ZERO);
    void handlePhyEvent(int channel, FlexRayPhyEvent& event);
    void receiveFrame(int channel, FlexRayPhyEvent& event);
    void deliverFrame(int channel, Packet& packet);
    void commitTransmission(Slot& slot);
    int minislotStart(int index) const;
    int currentMinislot() const;
    void startDynamicSegment();
    void endDynamicSegment();
    void startDynamicSlot(int channel, int index, int id);
    void scheduleDynamic(int channel, DynamicBoundary boundary, int macrotick);
    void handleDynamicBoundary(int channel);
    void finishDynamicSlot(int channel);
    void handleDynamicEvent(int channel, FlexRayPhyEvent& event);
    static const char *getStateName(State state);
    void setState(State next);
    void beginCycleMeasurements();
    void measureStaticSlot();
    void calculateClockCorrection();
    int countStartupPairs() const;
    void advanceCycle();
    int getMacrotick() const;
    void handleHostCommand(const FlexRayCommandReq& request);
    void sendWakeupConfiguration(int channel);
    void handleWakeupTimer();
    void handleWakeupNoiseTimer();
    void restartWakeupNoiseTimer();
    void clearWakeupTimers();
    void handleWakeupEvent(int channel, FlexRayPhyEvent& event);
    void finishWakeup(FlexRayWakeupStatus result);
    void notifyHostStatus(FlexRayHostStatus status, int channel, int result = 0);
    bool startupInProgress() const;
    bool sendingStartupFrames() const;
    bool canLeadColdstart() const;
    void enterStartupListen();
    void clearStartupTimers();
    void beginColdstartAttempt(bool sendCas);
    void handleStartupTimer(bool auxiliary);
    void handleStartupEvent(int channel, FlexRayPhyEvent& event);
    void receiveStartupFrame(int channel, FlexRayPhyEvent& event);
    void confirmStartupGrid();
    void abortStartup(const char *reason);
    bool startupCycleEnd();

  public:
    ~FlexRayController();
};

} // namespace inet::flexray

#endif
