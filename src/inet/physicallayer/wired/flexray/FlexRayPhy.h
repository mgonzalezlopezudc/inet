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

/**
 * FlexRay 10 Mbit/s wired physical layer module.
 *
 * Encodes and transmits frames and driven-low intervals onto the wired medium,
 * tracks concurrent receptions, samples the BSS reference strobe against the
 * local clock oscillator, decodes frames, and detects CAS and wakeup patterns.
 */
class INET_API FlexRayPhy : public OperationalBase
{
  protected:
    /**
     * State of an active incoming wire signal observed by the PHY.
     */
    struct Reception {
        /// Owned wire signal received from `wire$i`.
        std::unique_ptr<FlexRayWireSignal> signal;
        /// Simulation time when the signal started arriving.
        simtime_t start;
        /// Expected simulation time when the signal ends (updated on shortening).
        simtime_t end;
        /// Simulation time of the voted reference strobe at the second BSS bit.
        simtime_t referenceTime;
        /// Local clock timestamp captured at @ref referenceTime.
        clocktime_t reference;
        /// True if this reception overlapped with another active wire signal involving a frame.
        bool corrupted = false;
        /// True if reception was lost due to disabled driver, local transmission, blind interval, or truncated TSS.
        bool lost = false;
        /// True once @ref FlexRayPhyEvent::REFERENCE has been emitted for this reception.
        bool referenceReported = false;
        /// True once @ref FlexRayPhyEvent::HEADER has been evaluated for this reception.
        bool headerReported = false;
    };

    /// Reference to the node's `OscillatorBasedClock` module.
    ModuleRefByPar<IClock> clock;
    /// Signal emitted with the outgoing `FlexRayWireSignal` when transmission begins.
    simsignal_t wireTransmissionStartedSignal;
    /// Signal emitted with the outgoing transmission ID when transmission ends.
    simsignal_t wireTransmissionEndedSignal;
    /// Signal emitted with the incoming `FlexRayWireSignal` when reception begins.
    simsignal_t wireReceptionStartedSignal;
    /// Signal emitted with the update signal when an active reception duration changes.
    simsignal_t wireReceptionUpdatedSignal;
    /// Signal emitted with the frame ID when a frame transmission begins.
    simsignal_t frameTransmissionStartedSignal;
    /// Signal emitted with the simulation time when the channel becomes idle.
    simsignal_t channelIdleSignal;
    /// Signal emitted with `1` when a remote wakeup pattern is detected while asleep.
    simsignal_t remoteWakeupSignal;
    /// Combined incoming dominant level while wakeup collision monitoring is active.
    simsignal_t collisionWireLowSignal;
    /// Self-message driving bit milestones, reception completion, and wire inspection.
    cMessage *wireTimer = nullptr;
    /// Self-message ending the active local wire transmission.
    cMessage *txEndTimer = nullptr;
    /// Self-message notifying the controller that the non-null frame end bit was transmitted.
    cMessage *frameSentTimer = nullptr;
    /// Self-message marking channel idle after the 11-bit idle delimiter.
    cMessage *idleTimer = nullptr;
    /// Self-message firing when a wakeup pattern qualifies.
    cMessage *patternTimer = nullptr;
    /// Self-message firing when a driven-low wakeup collision persists for 5 bit times.
    cMessage *collisionTimer = nullptr;
    /// Active wire receptions keyed by incoming transmission ID.
    std::map<long, Reception> receptions;
    /// Copy of the currently transmitting non-null frame held until @ref frameSentTimer fires.
    std::unique_ptr<Packet> sentFrame;
    /// Transmission ID of the active local transmission, or `-1` when idle.
    long transmissionId = -1;
    /// Number of bit times to remain blind to wire activity after local transmission (`gdIgnoreAfterTx`).
    int ignoreAfterTx = 0;
    /// Simulation time until which incoming signals are ignored after local transmission.
    simtime_t blindUntil;
    /// Simulation time when the wire transitioned to driven-low during wakeup collision monitoring.
    simtime_t lowStart;
    /// Local clock time when the current low pulse began (used for CAS duration measurement).
    clocktime_t pulseLowClockStart;
    /// Simulation time when the 80-bit CHIRP frame threshold is reached.
    simtime_t thresholdTime;
    /// True while the channel is considered busy (non-idle).
    bool active = false;
    /// True once @ref FlexRayPhyEvent::THRESHOLD has been reported for the active busy interval.
    bool thresholdReported = false;
    /// True while the wire is observed driven low for collision monitoring.
    bool drivenLow = false;
    /// True when the local bus driver is awake and enabled.
    bool driverEnabled = true;
    /// True after a remote wakeup event has been latched while @ref driverEnabled is false.
    bool remoteWakeupLatched = false;
    /// True while collision monitoring is enabled during wakeup symbol transmission.
    bool monitorCollision = false;
    /// True while a non-frame low pulse is present on the wire.
    bool pulseLow = false;
    /// Maximum CAS low-phase duration in bit times (`gdCASRxLowMax`).
    int casRxLowMax = 97;
    /// Two-symbol wakeup pattern detector.
    FlexRayWakeupDetector wakeupDetector;

    /**
     * Initializes clock reference, signals, timers, and gate properties.
     * @param stage Current initialization stage.
     */
    void initialize(int stage) override;

    /**
     * Returns true for `INITSTAGE_PHYSICAL_LAYER`.
     * @param stage Initialization stage to query.
     * @return True if this module initializes in @p stage.
     */
    bool isInitializeStage(int stage) const override;

    /**
     * Returns true for `ModuleStartOperation::STAGE_PHYSICAL_LAYER`.
     * @param stage Start stage to query.
     * @return True if this module starts in @p stage.
     */
    bool isModuleStartStage(int stage) const override;

    /**
     * Returns true for `ModuleStopOperation::STAGE_PHYSICAL_LAYER`.
     * @param stage Stop stage to query.
     * @return True if this module stops in @p stage.
     */
    bool isModuleStopStage(int stage) const override;

    /**
     * Validates the 10 Mbit/s wire channel, sets initial driver state, and configures wakeup detection.
     * @param operation Lifecycle start operation context.
     */
    void handleStartOperation(LifecycleOperation *operation) override;

    /**
     * Clears channel state and cancels active timers on module stop.
     * @param operation Lifecycle stop operation context.
     */
    void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Clears channel state and cancels active timers on module crash.
     * @param operation Lifecycle crash operation context.
     */
    void handleCrashOperation(LifecycleOperation *operation) override;

    /**
     * Handles self-timers, arriving wire signals, and controller commands while operational.
     * @param message Incoming message, wire signal, or self-timer.
     */
    void handleMessageWhenUp(cMessage *message) override;

    /**
     * Discards incoming messages while the PHY is down.
     * @param message Incoming message to delete.
     */
    void handleMessageWhenDown(cMessage *message) override;

    /**
     * Encodes and transmits a frame or low interval specified by @p command.
     * @param command Transmission request from `FlexRayController`.
     */
    void startTransmission(FlexRayPhyCommand& command);

    /**
     * Completes or shortens the active local transmission and enters the post-TX blind interval.
     * @param shorten True to send a `finishTx` update shortening the ongoing wire transmission.
     */
    void endTransmission(bool shorten);

    /**
     * Registers a newly arrived or updated @ref FlexRayWireSignal and schedules wire inspection.
     * @param signal Wire signal received on `wire$i`.
     */
    void receiveWire(FlexRayWireSignal *signal);

    /// Evaluates active receptions, reference/header milestones, CAS/wakeup states, and channel idle transitions.
    void examineWire();

    /**
     * Decodes a completed frame reception and notifies the controller with `DECODED` or `ERROR`.
     * @param reception Completed reception entry to decode.
     */
    void completeReception(Reception& reception);

    /**
     * Emits `IDLE_START` and schedules @ref idleTimer after the 11-bit idle delimiter.
     * @param start Simulation time when wire activity ceased.
     */
    void scheduleIdle(simtime_t start);

    /// Aborts any active transmission, cancels timers, and resets channel reception state.
    void clearChannel();

    /**
     * Sends a @ref FlexRayPhyEvent indication to the controller.
     * @param kind PHY event classification.
     * @param start Event or signal start simulation time.
     * @param reference Captured local clock reference timestamp, if applicable.
     * @param packet Optional encapsulated packet (header or decoded frame).
     * @param reason Optional diagnostic reason string for error events.
     */
    void notify(FlexRayPhyEvent::Kind kind, simtime_t start, clocktime_t reference = CLOCKTIME_ZERO, Packet *packet = nullptr, const char *reason = nullptr);

    /**
     * Computes the simulation time @p ticks local oscillator microticks after now.
     * @param ticks Number of 25 ns nominal microticks.
     * @return Simulation time corresponding to the future local clock instant.
     */
    simtime_t afterMicroticks(int ticks) const;

    /**
     * Computes the simulation time of bit boundary @p bit within @p reception.
     * @param reception Active reception record.
     * @param bit Zero-based encoded bit index.
     * @return Simulation time of bit @p bit accounting for @ref FlexRayWireSignal::encodingOffset.
     */
    simtime_t atBit(const Reception& reception, int bit) const;

    /**
     * Computes the local oscillator strobe time at the second BSS bit of @p reception.
     * @param reception Active frame reception record.
     * @return Simulation time at which the receiver captures the reference timestamp.
     */
    simtime_t atReferenceStrobe(const Reception& reception) const;

    /**
     * Samples the current bit level of @p reception and updates @p next with its next edge time.
     * @param reception Active frame reception record.
     * @param next Reference updated with the earliest upcoming bit transition time.
     * @return Current logical wire level (`true` for high/recessive, `false` for low/dominant).
     */
    bool getFrameLevel(const Reception& reception, simtime_t& next) const;

    /**
     * Tracks non-frame low-pulse transitions and emits `CAS` when a low pulse matches CAS bounds.
     * @param low True if a non-frame low signal is currently active on the wire.
     * @param frameActive True if a frame signal is currently active on the wire.
     */
    void observeLowPulse(bool low, bool frameActive);

    /**
     * Feeds wire @p activity into @ref wakeupDetector and schedules or fires @ref patternTimer.
     * @param activity Current wire activity classification.
     */
    void observeWakeup(FlexRayWakeupDetector::Activity activity);

    /// Reports `WAKEUP_PATTERN` (when awake) or latches `REMOTE_WAKEUP` (when asleep).
    void reportWakeup();

  public:
    /// Cancels and deletes all PHY self-timers.
    ~FlexRayPhy();

    /**
     * Encodes frame bytes into a @ref FlexRayWireSignal with TSS, FSS, BSS, and FES/DTS framing.
     * @param signal Output wire signal populated with encoded bits and framing metadata.
     * @param bytes Raw serialized frame bytes (header, payload, and trailer).
     * @param tssBits Number of leading dominant TSS bits (`gdTSSTransmitter`).
     * @param dynamic True to append a dynamic trailing sequence (`DTS`) bit after FES.
     */
    static void encodeFrame(FlexRayWireSignal& signal, const std::vector<uint8_t>& bytes, int tssBits, bool dynamic);
};

} // namespace inet::flexray

#endif
