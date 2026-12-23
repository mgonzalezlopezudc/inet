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

/** Identity of a sync measurement emitted as details of the syncMeasured signal. */
class INET_API FlexRaySyncMeasurement : public cObject
{
  public:
    int frameId;
    int channel;
    int cycle;

    FlexRaySyncMeasurement(int frameId, int channel, int cycle) : frameId(frameId), channel(channel), cycle(cycle) {}
};

/**
 * FlexRay protocol communication controller module.
 *
 * Implements host transmit-buffer management, channel wakeup, coldstart and
 * integration startup, static and dynamic TDMA/FTDMA scheduling, frame
 * validation, and distributed clock synchronization.
 */
class INET_API FlexRayController : public OperationalBase
{
    friend class FlexRayTestSupport;

  protected:
    /**
     * Host-writable transmit buffer backing a configured slot/channel/cycle entry.
     */
    struct TransmitBuffer {
        /// Pointer to the immutable schedule entry for this buffer.
        const FlexRayTransmitConfiguration *configuration;
        /// Latest valid payload chunk written by the host, or nullptr if empty/invalid.
        Ptr<const Chunk> payload;
        /// Monotonically incremented version number updated on each host write or invalidation.
        uint64_t version = 0;
        /// True when @ref payload contains valid data ready for non-null transmission.
        bool valid = false;
    };

    /**
     * Per-channel runtime state for the currently active static or dynamic slot.
     */
    struct Slot {
        /// Transmit buffer latched at slot start for outgoing assembly, if any.
        TransmitBuffer *selected = nullptr;
        /// Latched buffer version corresponding to @ref selected.
        uint64_t version = 0;
        /// Assembled outgoing FlexRay frame awaiting transmission at the action point.
        std::unique_ptr<Packet> outgoing;
        /// Valid decoded incoming frame awaiting delivery at slot end.
        std::unique_ptr<Packet> incoming;
        /// Local clock timestamp of the received frame's reference strobe.
        clocktime_t reference;
        /// True while a communication element is open on the channel in this slot.
        bool elementOpen = false;
        /// True if a spanning frame requires waiting for channel idle before decoding again.
        bool waitForIdle = false;
        /// True if an incoming frame failed static/dynamic slot content checks.
        bool contentError = false;
        /// True once the PHY confirmed transmission of @ref outgoing.
        bool frameSent = false;
        /// True if a valid buffer snapshot was selected for this slot.
        bool snapshotValid = false;
    };

    /**
     * Per-channel state machine variables tracking the FlexRay dynamic segment.
     */
    struct DynamicChannel {
        /// Current 1-based minislot index within the dynamic segment.
        int index = 0;
        /// Current dynamic slot ID, or `0` after the dynamic segment ends or hits cutoff.
        int id = 0;
        /// Next minislot index scheduled for slot advancement.
        int nextIndex = 0;
        /// Minislot index in which the current dynamic element began.
        int elementIndex = 0;
        /// Minislot index in which channel idle was last entered.
        int idleIndex = 0;
        /// Simulation time when the current dynamic slot opened.
        simtime_t start;
        /// True if channel activity has been observed in the current dynamic slot.
        bool occupied = false;
        /// True if the frame threshold (CHIRP) was reached during the current dynamic element.
        bool threshold = false;
        /// True if a dynamic trailing sequence (DTS) was decoded in the current slot.
        bool dts = false;
        /// True while this node is actively transmitting in the current dynamic slot.
        bool transmitting = false;
        /// True if noise-induced idle requires skipping a slot ID on the next advance.
        bool skipSlot = false;
        /// True if transmission is blocked in the immediately following dynamic slot.
        bool blockNext = false;
    };

    /**
     * Macrotick boundary event kinds scheduled on @ref boundaryTimer.
     */
    enum Boundary {
        /// Start of a new communication cycle.
        CYCLE_START,
        /// Action point of the current static slot.
        STATIC_ACTION,
        /// End of the current static slot.
        STATIC_END,
        /// Start of the dynamic segment.
        DYNAMIC_START,
        /// Start of the symbol window.
        SYMBOL_WINDOW_START,
        /// Start of the network idle time (NIT).
        NETWORK_IDLE_START,
        /// End of the communication cycle.
        CYCLE_END
    };

    /**
     * Dynamic segment timer event kinds scheduled on @ref dynamicTimers.
     */
    enum DynamicBoundary {
        /// Minislot action point for starting a queued dynamic frame transmission.
        DYNAMIC_ACTION,
        /// Advance to the next minislot and dynamic slot ID.
        DYNAMIC_ADVANCE,
        /// Dynamic segment transmission cutoff point (`gNumberOfMinislots - gdDynamicSlotIdlePhase`).
        DYNAMIC_CUTOFF,
        /// Resynchronization step advancing the slot ID while reception continues.
        DYNAMIC_RESYNC
    };

    /**
     * FlexRay Protocol Operation Control (POC) states.
     */
    enum State {
        /// Configuration complete; waiting for wakeup or run command.
        READY = 0,
        /// Fully synchronized and actively participating in communication.
        NORMAL_ACTIVE = 1,
        /// Synchronized receive-only state entered after recoverable clock-correction loss.
        NORMAL_PASSIVE = 2,
        /// Communication halted due to fatal clock correction loss.
        HALT = 3,
        /// Initial/reconfiguration state accepting configuration commands.
        CONFIG = 4,
        /// Listening for bus activity or idle timeout before sending wakeup symbols.
        WAKEUP_LISTEN = 5,
        /// Transmitting the configured wakeup pattern on @ref wakeupChannel.
        WAKEUP_SEND = 6,
        /// Listening after a wakeup collision to identify the cause.
        WAKEUP_DETECT = 7,
        /// Leading coldstart node listening for bus quietness before sending CAS.
        COLDSTART_LISTEN = 8,
        /// Leading coldstart node transmitting CAS and startup frames to resolve contention.
        COLDSTART_COLLISION_RESOLUTION = 9,
        /// Leading coldstart node verifying sync/startup frames from another node.
        COLDSTART_CONSISTENCY_CHECK = 10,
        /// Inter-attempt pause between coldstart collision resolution attempts.
        COLDSTART_GAP = 11,
        /// Integrating node listening for a valid even/odd startup frame pair.
        INTEGRATION_LISTEN = 12,
        /// Integrating node locking its local macrotick grid to a candidate startup pair.
        INITIALIZE_SCHEDULE = 13,
        /// Key-slot integrating node checking consistency of observed startup frames.
        INTEGRATION_COLDSTART_CHECK = 14,
        /// Key-slot integrating node joining startup frame transmission before `NORMAL_ACTIVE`.
        COLDSTART_JOIN = 15,
        /// Non-key-slot integrating node verifying two consecutive valid startup cycle pairs.
        INTEGRATION_CONSISTENCY_CHECK = 16
    };

    /**
     * Candidate even-cycle startup frame observed during integration.
     */
    struct StartupCandidate {
        /// Frame ID of the candidate startup frame.
        int frameId = 0;
        /// Even cycle counter carried in the candidate frame header.
        int evenCycle = 0;
        /// Local clock timestamp of the candidate frame's reference strobe.
        clocktime_t reference;
    };

    /// Reference to the node's `OscillatorBasedClock` module.
    ModuleRefByPar<IClock> clock;
    /// Reference to the cluster-wide `FlexRayClusterConfiguration` module.
    ModuleRefByPar<FlexRayClusterConfiguration> configuration;
    /// Cached cluster cycle configuration pointer.
    const FlexRayCycleConfiguration *cycle = nullptr;
    /// Cached per-node configuration pointer.
    const FlexRayNodeConfiguration *node = nullptr;
    /// Transmit buffers keyed by `(slotId, channel, cycleRepetition, cycleOffset)`.
    std::map<FlexRayBufferKey, TransmitBuffer> buffers;
    /// Per-channel current slot state (`[channel A, channel B]`).
    std::array<Slot, 2> slots;
    /// Clock event driving static, symbol-window, NIT, and cycle boundaries.
    ClockEvent *boundaryTimer = nullptr;
    /// Per-channel clock events driving dynamic minislot boundaries.
    std::array<ClockEvent *, 2> dynamicTimers = {};
    /// Per-channel dynamic segment state.
    std::array<DynamicChannel, 2> dynamicChannels;
    /// Local clock time at the start of the current communication cycle.
    clocktime_t cycleStart;
    /// Simulation time at the start of the current static slot.
    simtime_t staticSlotStart;
    /// Current FlexRay cycle counter (`0..cycleCountMax`).
    int cycleCount = 0;
    /// Current 1-based static slot counter, or `0` outside the static segment.
    int staticSlot = 0;
    /// True while the TDMA cycle schedule is executing.
    bool running = false;
    /// True while inside the dynamic segment of a cycle.
    bool dynamicSegment = false;
    /// True when clock measurement and correction are active.
    bool synchronize = false;
    /// Current POC state of the controller.
    State state = CONFIG;
    /// Distributed clock offset and rate correction calculator.
    FlexRayClockCorrection correction;
    /// Most recently computed offset correction term.
    FlexRayClockCorrection::Term offsetTerm, rateTerm;
    /** @var rateTerm
     * Most recently computed rate correction term.
     */
    /// Rate correction (microticks) currently applied across macroticks of this cycle.
    int appliedRate = 0;
    /// Consecutive double cycles with missing clock correction terms.
    int missingDoubleCycles = 0;
    /// Consecutive double cycles with valid correction while in `NORMAL_PASSIVE`.
    int passiveRecoveryPairs = 0;
    /// Clock event governing wakeup listen, symbol transmit, and collision detect timeouts.
    ClockEvent *wakeupTimer = nullptr;
    /// Clock event enforcing the `gListenNoise * pdListenTimeout` wakeup noise limit.
    ClockEvent *wakeupNoiseTimer = nullptr;
    /// Per-channel driver awake flags (`[A, B]`).
    std::array<bool, 2> driverAwake = {};
    /// Per-channel bus-busy flags updated from PHY `START`/`IDLE` events.
    std::array<bool, 2> channelBusy = {};
    /// Per-channel flags indicating whether the 80-bit frame threshold was reached.
    std::array<bool, 2> channelFrameThreshold = {};
    /// Zero-based channel index selected for wakeup transmission.
    int wakeupChannel = 0;
    /// Number of wakeup symbols transmitted so far in `WAKEUP_SEND`.
    int wakeupSymbolsSent = 0;
    /// Primary clock event for startup listen/integration timeouts.
    ClockEvent *startupTimer = nullptr;
    /// Auxiliary clock event for startup noise timeout and initial schedule alignment.
    ClockEvent *startupAuxTimer = nullptr;
    /// Per-channel even-cycle startup frame candidates.
    std::array<StartupCandidate, 2> startupCandidates;
    /// Latest reference strobe timestamps observed on each channel during startup.
    std::array<clocktime_t, 2> startupReference;
    /// Bitmasks of channels receiving valid startup frames per `(frameId, cycleParity)`.
    std::map<int, std::array<unsigned, 2>> startupIdentities;
    /// Selected startup channel index (`0` or `1`), or `-1` before selection.
    int startupChannel = -1;
    /// Frame ID of the startup schedule source selected during integration.
    int startupSourceId = 0;
    /// Remaining coldstart attempts allowed.
    int coldstartAttempts = 0;
    /// Cycle counter used within startup states.
    int startupCycles = 0;
    /// Consecutive valid startup pairs counted in `INTEGRATION_CONSISTENCY_CHECK`.
    int consecutiveStartupPairs = 0;
    /// True while coldstart leading is inhibited until `FLEXRAY_ALLOW_COLDSTART`.
    bool coldstartInhibited = true;
    /// True once the macrotick grid has been initialized in `INITIALIZE_SCHEDULE`.
    bool startupGrid = false;
    /// True once the second frame of the candidate startup pair is decoded and verified.
    bool startupConfirmed = false;

    /// Signal emitted with the cycle number at each cycle start.
    simsignal_t cycleStartedSignal;
    /// Signal emitted with the slot ID at each static slot start.
    simsignal_t staticSlotStartedSignal;
    /// Signal emitted with the assembled `Packet` when a frame is prepared for transmission.
    simsignal_t frameAssembledSignal;
    /// Signal emitted with a rejection reason string when a received frame is rejected.
    simsignal_t frameRejectedSignal;
    /// Signal emitted with a rejection reason string when a host buffer write is rejected.
    simsignal_t hostWriteRejectedSignal;
    /// Signal emitted with a @ref FlexRayBufferEvent on buffer and snapshot transitions.
    simsignal_t bufferEventSignal;
    /// Signal emitted with the sent `Packet` when the PHY confirms frame transmission.
    simsignal_t frameSentSignal;
    /// Signals (`dynamicSlotA`, `dynamicSlotB`) emitted with the active dynamic slot ID per channel.
    std::array<simsignal_t, 2> dynamicSlotSignals;
    /// Signal emitted with the channel index when a dynamic frame is aborted at segment cutoff.
    simsignal_t dynamicOverrunSignal;
    /// Signal emitted with the cycle number when the symbol window begins.
    simsignal_t symbolWindowStartedSignal;
    /// Signal emitted with the cycle number when the NIT begins.
    simsignal_t networkIdleStartedSignal;
    /// Signal emitted with the new POC state on state transitions.
    simsignal_t stateSignal, syncMeasuredSignal, syncOverflowSignal, startupIdentityEligibleSignal;
    /** @var syncMeasuredSignal
     * Signal emitted with measured sync frame deviation in microticks and FlexRaySyncMeasurement details.
     */
    /** @var syncOverflowSignal
     * Signal emitted with the frame ID when sync measurement capacity is exceeded.
     */
    /// Signal emitted with the computed offset correction value in microticks.
    simsignal_t offsetCorrectionSignal, offsetStatusSignal, rateCorrectionSignal, rateStatusSignal;
    /** @var offsetStatusSignal
     * Signal emitted with the @ref FlexRayClockCorrection::Status of the offset correction term.
     */
    /** @var rateCorrectionSignal
     * Signal emitted with the computed rate correction value in microticks.
     */
    /** @var rateStatusSignal
     * Signal emitted with the @ref FlexRayClockCorrection::Status of the rate correction term.
     */
    /// Signal emitted with the @c FlexRayWakeupStatus result when wakeup finishes.
    simsignal_t wakeupResultSignal, hostCommandRejectedSignal;
    /** @var hostCommandRejectedSignal
     * Signal emitted with a reason string when a host command is rejected.
     */
    /// Signal emitted with the channel index when a collision avoidance symbol (CAS) is sent.
    simsignal_t casSentSignal, coldstartAttemptsSignal, startupChannelSignal, startupGridSignal, startupAbortedSignal;
    /** @var coldstartAttemptsSignal
     * Signal emitted with remaining coldstart attempts when an attempt begins.
     */
    /** @var startupChannelSignal
     * Signal emitted with the selected startup channel index (`0` or `1`).
     */
    /** @var startupGridSignal
     * Signal emitted with the startup channel index when the macrotick grid locks.
     */
    /** @var startupAbortedSignal
     * Signal emitted with the aborted POC state when startup fails and resets.
     */

    /**
     * Initializes timers, signal IDs, watches, and registers the FlexRay service.
     * @param stage Current initialization stage.
     */
    void initialize(int stage) override;

    /**
     * Returns true for `INITSTAGE_LINK_LAYER`.
     * @param stage Initialization stage to query.
     * @return True if this module initializes in @p stage.
     */
    bool isInitializeStage(int stage) const override;

    /**
     * Returns true for `ModuleStartOperation::STAGE_LINK_LAYER`.
     * @param stage Start stage to query.
     * @return True if this module starts in @p stage.
     */
    bool isModuleStartStage(int stage) const override;

    /**
     * Returns true for `ModuleStopOperation::STAGE_LINK_LAYER`.
     * @param stage Stop stage to query.
     * @return True if this module stops in @p stage.
     */
    bool isModuleStopStage(int stage) const override;

    /**
     * Validates clock/oscillator constraints, initializes channel drivers, and creates transmit buffers.
     * @param operation Lifecycle start operation context.
     */
    void handleStartOperation(LifecycleOperation *operation) override;

    /**
     * Stops the controller and clears timers and buffers on graceful shutdown.
     * @param operation Lifecycle stop operation context.
     */
    void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Stops the controller and clears timers and buffers on node crash.
     * @param operation Lifecycle crash operation context.
     */
    void handleCrashOperation(LifecycleOperation *operation) override;

    /**
     * Dispatches clock timers, host writes/commands, and PHY events while operational.
     * @param message Incoming message or scheduled `ClockEvent`.
     */
    void handleMessageWhenUp(cMessage *message) override;

    /**
     * Discards incoming messages while the controller is down.
     * @param message Incoming message to delete.
     */
    void handleMessageWhenDown(cMessage *message) override;

    /// Cancels schedule/startup/wakeup timers, clears buffers, and resets state to `CONFIG`.
    void clearController();

    /// Cancels schedule timers, resolves active snapshots, and clears running flags.
    void cancelSchedule();

    /**
     * Validates and applies a host transmit-buffer write or invalidation packet.
     * @param packet Host packet carrying a `FlexRayReq` tag.
     */
    void updateBuffer(Packet& packet);

    /**
     * Starts synchronized or unsynchronized TDMA scheduling at a specified cycle and clock epoch.
     * @param count Initial cycle counter value (`0..cycleCountMax`).
     * @param epoch Local clock time corresponding to macrotick `0` of @p count.
     * @param synchronize True to enable sync frame measurement and clock correction.
     */
    void startAtEpoch(int count, clocktime_t epoch, bool synchronize = false);

    /**
     * Schedules @ref boundaryTimer for @p boundary at cycle-relative @p macrotick.
     * @param boundary Boundary event type to schedule.
     * @param macrotick Target macrotick within the current cycle.
     */
    void scheduleBoundary(Boundary boundary, int macrotick);

    /**
     * Computes the local clock time corresponding to cycle-relative @p macrotick.
     * @param macrotick Macrotick offset within the current cycle.
     * @return Local clock time adjusted for applied rate and (in odd NIT) offset correction.
     */
    clocktime_t timeAtMacrotick(int macrotick) const;

    /// Executes the next scheduled static/cycle boundary action from @ref boundaryTimer.
    void handleBoundary();

    /// Starts a static slot, assembles frames on attached channels, and schedules its action point.
    void beginStaticSlot();

    /// Measures sync deviations, checks spanning frames, delivers frames, and commits transmissions at static slot end.
    void endStaticSlot();

    /**
     * Assembles an outgoing frame for @p channel and @p slotId from a matching transmit buffer snapshot.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param slotId Static or dynamic slot identifier.
     */
    void assembleFrame(int channel, int slotId);

    /**
     * Sends the assembled outgoing frame on @p channel to the PHY.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param dynamic True for dynamic segment transmissions; false for static slots.
     * @param stopTime Minimum transmission end clock time for dynamic frames.
     */
    void transmitFrame(int channel, bool dynamic, clocktime_t stopTime = CLOCKTIME_ZERO);

    /**
     * Processes a physical-layer event arriving from the PHY of @p channel.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param event Physical-layer event indication.
     */
    void handlePhyEvent(int channel, FlexRayPhyEvent& event);

    /**
     * Validates a decoded frame's timing, header/frame CRCs, and slot content rules.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param event Decoded PHY event encapsulating the received frame packet.
     */
    void receiveFrame(int channel, FlexRayPhyEvent& event);

    /**
     * Strips link-layer framing and delivers a valid non-null frame payload to the host.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param packet Validated FlexRay frame packet.
     */
    void deliverFrame(int channel, Packet& packet);

    /**
     * Resolves a slot's transmit snapshot and clears single-shot buffers if transmitted.
     * @param slot Per-channel slot state to finalize.
     */
    void commitTransmission(Slot& slot);

    /**
     * Computes the starting macrotick of a 1-based minislot index.
     * @param index 1-based minislot index within the dynamic segment.
     * @return Cycle-relative macrotick at which minislot @p index starts.
     */
    int minislotStart(int index) const;

    /**
     * Returns the 1-based minislot index active at the current local clock time.
     * @return Current minislot index (`1..minislots + 1`).
     */
    int currentMinislot() const;

    /// Initializes dynamic segment state and opens the first dynamic slot on attached channels.
    void startDynamicSegment();

    /// Cancels dynamic timers, finalizes open dynamic slots, and exits the dynamic segment.
    void endDynamicSegment();

    /**
     * Opens a dynamic slot on @p channel at minislot @p index for slot ID @p id.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param index 1-based minislot index where the slot opens.
     * @param id Dynamic slot identifier (`> staticSlots`).
     */
    void startDynamicSlot(int channel, int index, int id);

    /**
     * Schedules the dynamic timer for @p channel at @p macrotick.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param boundary Dynamic boundary event kind to schedule.
     * @param macrotick Cycle-relative target macrotick.
     */
    void scheduleDynamic(int channel, DynamicBoundary boundary, int macrotick);

    /**
     * Processes a dynamic segment timer expiration for @p channel.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     */
    void handleDynamicBoundary(int channel);

    /**
     * Delivers any validated incoming frame and commits outgoing transmission state for a dynamic slot.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     */
    void finishDynamicSlot(int channel);

    /**
     * Processes PHY events occurring on @p channel during the dynamic segment.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param event Physical-layer event indication.
     */
    void handleDynamicEvent(int channel, FlexRayPhyEvent& event);

    /**
     * Returns the human-readable name for a controller POC @p state.
     * @param state POC state enumerator.
     * @return Null-terminated state name string.
     */
    static const char *getStateName(State state);

    /**
     * Transitions the controller to @p next and emits @ref stateSignal if changed.
     * @param next Target POC state.
     */
    void setState(State next);

    /// Initializes per-cycle sync frame measurement tables at cycle start.
    void beginCycleMeasurements();

    /// Evaluates received sync/startup frames at the end of a static slot.
    void measureStaticSlot();

    /// Computes cycle offset (every cycle) and rate (odd cycles) clock correction terms in the NIT.
    void calculateClockCorrection();

    /**
     * Counts distinct remote startup frame IDs observed on the same channel in both even and odd cycles.
     * @return Number of complete remote startup pairs excluding the local key slot.
     */
    int countStartupPairs() const;

    /// Applies clock correction health checks, updates @ref cycleStart and @ref cycleCount, and schedules the next cycle.
    void advanceCycle();

    /**
     * Returns the current cycle-relative macrotick index based on the local clock.
     * @return Macrotick index in `[0, macroPerCycle - 1]`.
     */
    int getMacrotick() const;

    /**
     * Executes a host control command (`FlexRayCommandReq`) if permitted in the current state.
     * @param request Host command request tag.
     */
    void handleHostCommand(const FlexRayCommandReq& request);

    /**
     * Sends wakeup and CAS detection timing parameters to the PHY on @p channel.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     */
    void sendWakeupConfiguration(int channel);

    /// Handles @ref wakeupTimer expiration during wakeup listen, send, or collision detection.
    void handleWakeupTimer();

    /// Handles @ref wakeupNoiseTimer expiration to permit wakeup transmission if a channel is idle.
    void handleWakeupNoiseTimer();

    /// Cancels and reschedules @ref wakeupNoiseTimer for `listenNoise * listenTimeout`.
    void restartWakeupNoiseTimer();

    /// Cancels both @ref wakeupTimer and @ref wakeupNoiseTimer if scheduled.
    void clearWakeupTimers();

    /**
     * Handles wakeup-related PHY indications on @p channel.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param event Physical-layer event indication.
     */
    void handleWakeupEvent(int channel, FlexRayPhyEvent& event);

    /**
     * Completes the wakeup procedure, returns to `READY`, and notifies the host of @p result.
     * @param result Final wakeup outcome code.
     */
    void finishWakeup(FlexRayWakeupStatus result);

    /**
     * Sends a `FlexRayStatusInd` message to the host gate if connected.
     * @param status Host status event type.
     * @param channel Zero-based channel index associated with the status.
     * @param result Optional result code (e.g., `FlexRayWakeupStatus`).
     */
    void notifyHostStatus(FlexRayHostStatus status, int channel, int result = 0);

    /**
     * Checks whether the controller is currently in any coldstart or integration startup state.
     * @return True if in `COLDSTART_LISTEN` through `INTEGRATION_CONSISTENCY_CHECK`.
     */
    bool startupInProgress() const;

    /**
     * Checks whether the controller is allowed to transmit startup frames in its current state.
     * @return True in `COLDSTART_COLLISION_RESOLUTION`, `COLDSTART_CONSISTENCY_CHECK`, or `COLDSTART_JOIN`.
     */
    bool sendingStartupFrames() const;

    /**
     * Checks whether this node may initiate coldstart as a leading coldstarter.
     * @return True when coldstart is not inhibited, a key slot is configured, and more than one attempt remains.
     */
    bool canLeadColdstart() const;

    /// Resets startup state and enters `COLDSTART_LISTEN` or `INTEGRATION_LISTEN`.
    void enterStartupListen();

    /// Cancels @ref startupTimer and @ref startupAuxTimer if scheduled.
    void clearStartupTimers();

    /**
     * Decrements @ref coldstartAttempts and enters `COLDSTART_COLLISION_RESOLUTION`.
     * @param sendCas True to transmit a collision avoidance symbol and start the leader schedule.
     */
    void beginColdstartAttempt(bool sendCas);

    /**
     * Handles expiration of @ref startupTimer or @ref startupAuxTimer during startup.
     * @param auxiliary True for @ref startupAuxTimer; false for @ref startupTimer.
     */
    void handleStartupTimer(bool auxiliary);

    /**
     * Processes startup-relevant PHY events on @p channel.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param event Physical-layer event indication.
     */
    void handleStartupEvent(int channel, FlexRayPhyEvent& event);

    /**
     * Validates a decoded frame as an even/odd startup pair candidate during integration.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param event Decoded PHY event carrying the candidate startup frame.
     */
    void receiveStartupFrame(int channel, FlexRayPhyEvent& event);

    /// Finalizes schedule integration and transitions to `INTEGRATION_COLDSTART_CHECK` or `INTEGRATION_CONSISTENCY_CHECK`.
    void confirmStartupGrid();

    /**
     * Aborts the current startup attempt, emits @ref startupAbortedSignal, and re-enters startup listen.
     * @param reason Human-readable abort reason for logging.
     */
    void abortStartup(const char *reason);

    /**
     * Evaluates startup progression at the end of a communication cycle.
     * @return True if the TDMA schedule remains running after this cycle-end transition.
     */
    bool startupCycleEnd();

  public:
    /// Cancels and deletes all allocated clock event timers.
    ~FlexRayController();
};

} // namespace inet::flexray

#endif
