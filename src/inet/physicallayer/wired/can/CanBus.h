//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANBUS_H
#define __INET_CANBUS_H

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"

namespace inet {
namespace physicallayer {

/** Local ACK interval reported as details of canAckPulseScheduled. */
struct INET_API CanAckPulse : public cObject
{
    const simtime_t start;
    const simtime_t end;

    CanAckPulse(simtime_t start, simtime_t end) : start(start), end(end) {}
};

/**
 * Shared wired-AND Controller Area Network (CAN) bus physical medium model.
 *
 * Arbitrates simultaneous node bids using ISO 11898-1:2024 CSMA/CR bit
 * priority, detects post-arbitration collisions among tied transmitters,
 * simulates error and overload flag superposition, enforces IFS and bus-off /
 * protocol-exception integration sequences, and optionally evaluates
 * propagation delay, bit-timing compatibility, waveform sampling, ACK slot
 * timing, and receiver trailer validation.
 */
class INET_API CanBus : public SimpleModule
{
  protected:
    /**
     * Current bus state-machine phase.
     */
    enum class BusPhase {
        IDLE,           ///< Bus is recessive and idle; ready for arbitration bids.
        ARBITRATION,    ///< Collecting arbitration bids within `arbitrationWindow`.
        DATA,           ///< Winning frame(s) actively transmitting on the bus.
        ERROR_OVERLOAD, ///< Error or overload flag plus 8-bit delimiter active.
        IFS             ///< 3-bit Intermission (Interframe Space) following a frame or error.
    };

    /// @name Core bus state and configuration
    /// @{
    BusPhase phase = BusPhase::IDLE;              ///< Current bus phase.
    simtime_t phaseStartTime = SIMTIME_ZERO;      ///< Simulation time when `phase` was entered.
    simtime_t arbitrationWindow = SIMTIME_ZERO;   ///< Coincidence window for simultaneous arbitration bids.
    bps nominalBitrate = bps(500000);             ///< Bus-wide nominal bit rate.

    bool enablePropagationDelay = false;          ///< Enable propagation-segment budget checks and ACK delays.
    double busLength = 0.0;                       ///< Default bus length in meters when `nodePositions` is empty.
    double propagationSpeed = 2e8;                ///< Signal propagation speed along the bus in m/s.
    bool reportArbitrationLossAtBitTime = false;  ///< Delay `CAN_SIG_ARB_LOST` notifications until the losing bit time.
    bool anyBitTimingCheckEnabled = false;        ///< True if at least one port requested bit-timing checks.
    bool enableNominalSampling = false;           ///< Enable quantum-grid waveform sampling at compatible receivers.
    bool enableAckTiming = false;                 ///< Enable propagation-aware ACK pulse sampling at transmitters.
    bool enableReceiverTrailerSampling = false;   ///< Enable per-receiver ACK/EOF trailer validation and overload checks.
    /// @}

    /**
     * Dominant ACK pulse interval emitted by a receiver at its own port.
     */
    struct AckPulse {
        simtime_t start; ///< Start time of the dominant ACK bit at the receiver.
        simtime_t end;   ///< End time of the dominant ACK bit at the receiver.
    };

    /**
     * Per-transmitter ACK slot observation state during timed ACK sampling.
     */
    struct AckObservation {
        int port;                                 ///< Transmitter port index.
        simtime_t sampleTime;                     ///< Next scheduled sample point time.
        int sampleIndex = 0;                      ///< Zero-based sample step within the ACK/delimiter sequence.
        int dominantSamples = 0;                  ///< Count of dominant samples observed (for CAN FD 2-bit ACK tolerance).
        std::optional<can::CanErrorType> result;  ///< Resolved ACK outcome (`CAN_ERR_NONE`, `CAN_ERR_ACK`, or `CAN_ERR_BIT`).
    };

    /**
     * Action scheduled at a receiver during trailer (ACK/EOF) sampling.
     */
    enum class ReceiverTrailerAction {
        DELIVER,            ///< Deliver validated frame to the receiver port.
        FORM_ERROR,         ///< Raise a form error due to dominant delimiter/EOF sample.
        OVERLOAD,           ///< Trigger a reactive overload frame on a dominant final EOF bit.
        PROTOCOL_EXCEPTION  ///< Enter protocol-exception integration instead of raising an error.
    };

    /**
     * Scheduled per-receiver trailer validation event payload.
     */
    struct ReceiverTrailerEvent {
        ReceiverTrailerAction action; ///< Action to execute when the timer fires.
        int port;                     ///< Target receiver port index.
        int64_t frameId;              ///< OMNeT++ message ID of the associated `activeFrame`.
        bps rate;                     ///< Nominal bit rate for error/overload signalling.
        CanSignal *delivery;          ///< Cloned `CAN_SIG_DATA_FRAME` signal (non-null for `DELIVER`).
        bool reportDelivery;          ///< True if this event should emit `packetReceivedSignal` once.
    };

    /**
     * Per-port bit-timing parameters reported by CanPhy / CanMac.
     */
    struct PortTimingConfig {
        bool checkEnabled = false;          ///< True if bit-timing checks/sampling are enabled on this port.
        bps nominalBitrate = bps(500000);   ///< Port nominal bit rate.
        bps fdDataBitrate = bps(2000000);   ///< Port CAN FD data bit rate.
        bps xlDataBitrate = bps(10000000);  ///< Port CAN XL data bit rate.
        double fdDataSamplePoint = 0.75;    ///< Port CAN FD data-phase sample point fraction.
        int timeQuanta = 16;                ///< Time quanta per bit.
        int propSeg = 5;                    ///< Propagation Segment in time quanta.
        int phaseSeg1 = 6;                  ///< Phase Buffer Segment 1 in time quanta.
        int phaseSeg2 = 4;                  ///< Phase Buffer Segment 2 in time quanta.
        int sjw = 2;                        ///< Synchronization Jump Width in time quanta.
        double oscillatorTolerance = 0.0;   ///< Oscillator tolerance df.
    };

    /// @name Per-port state arrays
    /// @{
    std::vector<bool> portActive;                        ///< True if port has joined and not withdrawn.
    std::vector<bool> portHasRxFaultSchedule;            ///< True if port PHY requested `CAN_SIG_FRAME_START` fault triggers.
    std::vector<int> portCapability;                     ///< Port controller capability enum value.
    std::vector<bool> portListenOnly;                    ///< Port is in listen-only mode.
    std::vector<bool> portRestrictedOperation;           ///< Port is in restricted operation mode.
    std::vector<bool> portErrorSignalling;               ///< Port participates in active/passive error signalling.
    std::vector<bool> portProtocolExceptionHandling;     ///< Port supports protocol exception integration.
    std::vector<can::CanErrorState> portErrorState;      ///< Port fault confinement state.
    std::vector<bool> portBusOffRestartRequested;        ///< Port requested 128x11 recessive bus-off recovery.
    std::vector<bool> portInProtocolException;           ///< Port is integrating on 11 consecutive recessive bits.
    std::vector<simtime_t> portRecessiveSince;           ///< Start time of uninterrupted recessive bus observation for port.
    std::vector<PortTimingConfig> portTiming;            ///< Bit-timing configuration per port.
    std::vector<double> portPositions;                   ///< Linear bus positions (meters) indexed by port.
    std::map<int, CanSignal *> pendingBids;              ///< Arbitration bids received during `BusPhase::ARBITRATION`.
    /// @}

    /// @name Active frame and error/overload tracking
    /// @{
    std::vector<int> activeWinnerPorts;                  ///< Ports transmitting the winning frame (may have >1 on ID tie).
    std::set<int> failedTransmitterPorts;                ///< Co-winners retired by a local/passive error during shared TX.
    std::multimap<simtime_t, int> pendingTransmitterBitErrors; ///< Scheduled TDC/loop-delay transmitter bit errors by time.
    std::set<int> erroredRxPorts;                        ///< Receiver ports that encountered an error during the current frame.
    std::vector<AckPulse> ackPulses;                     ///< Receiver ACK pulse intervals indexed by port.
    std::map<cMessage *, ReceiverTrailerEvent> receiverTrailerEvents; ///< Pending per-receiver trailer timers.
    std::vector<AckObservation> ackObservations;         ///< Timed ACK observations for active transmitters.
    bool sampleReceiverTrailer = false;                  ///< True when per-receiver trailer sampling is active for current frame.
    int consecutiveOverloadCount = 0;                    ///< Consecutive overload frames emitted during current IFS sequence (max 2).
    bool currentErrorIsOverload = false;                 ///< True if `BusPhase::ERROR_OVERLOAD` is an overload frame rather than error.
    int recessiveBitsAtIntermissionEnd = 11;             ///< Recessive bit count accumulated at end of delimiter + IFS.
    CanSignal *activeFrame = nullptr;                    ///< Winning `CAN_SIG_ARB_BID` signal representing the frame on the wire.
    int64_t lastFinishedFrameId = -1;                    ///< Message ID of the most recently finished data frame.
    std::vector<int> pendingErrorDetectorPorts;          ///< Ports designated as error detectors for a scheduled abort.
    can::CanErrorType pendingErrorType = can::CAN_ERR_NONE; ///< Error type for the scheduled `errorAbortTimer`.
    bool pendingErrorActiveFlag = true;                  ///< Whether the scheduled error flag is active (dominant) or passive.
    simtime_t errorFlagStartTime = SIMTIME_ZERO;         ///< Start time of the active error/overload flag superposition window.
    simtime_t errorDominantEndTime = SIMTIME_ZERO;       ///< Current end time of dominant error/overload flag bits.
    /// @}

    /// @name Bus timers
    /// @{
    cMessage *arbTimer = nullptr;                        ///< Ends `arbitrationWindow` and resolves pending bids.
    cMessage *ackSampleTimer = nullptr;                  ///< Samples receiver ACK pulses at transmitter sample points.
    cMessage *ackSlotTimer = nullptr;                    ///< Evaluates ACK status at the end of the ACK slot.
    cMessage *frameEndTimer = nullptr;                   ///< Marks the end of EOF for the active frame.
    cMessage *receiveValidTimer = nullptr;               ///< Triggers frame delivery before the final EOF bit when signalling.
    cMessage *errorAbortTimer = nullptr;                 ///< Aborts the in-flight frame at the scheduled fault/collision time.
    cMessage *transmitterBitErrorTimer = nullptr;        ///< Fires transmitter loop-delay / SSP bit-error checks.
    cMessage *resXlErrorTimer = nullptr;                 ///< Fires when receivers observe a recessive CAN XL `resXL` bit.
    cMessage *errorEndTimer = nullptr;                   ///< Ends the error/overload flag + delimiter and enters IFS.
    cMessage *ifsTimer = nullptr;                        ///< Ends Intermission and returns the bus to IDLE.
    cMessage *idleRecessiveTimer = nullptr;              ///< Completes 11-bit recessive integration while bus is IDLE.
    std::vector<cMessage *> arbLostTimers;               ///< Scheduled delayed `CAN_SIG_ARB_LOST` notifications.
    /// @}

    /// @name Statistics signals
    /// @{
    static simsignal_t packetReceivedSignal;             ///< Emitted with delivered `CanSignal` on successful reception.
    static simsignal_t canBusArbitrationTimeSignal;      ///< Emitted with duration of each arbitration phase.
    static simsignal_t canBusDataTimeSignal;             ///< Emitted with duration of each data phase.
    static simsignal_t canBusErrorTimeSignal;            ///< Emitted with duration of each error frame phase.
    static simsignal_t canBusOverloadTimeSignal;         ///< Emitted with duration of each overload frame phase.
    static simsignal_t canBusIfsTimeSignal;              ///< Emitted with duration of each IFS phase.
    static simsignal_t canBusNominalTimeSignal;          ///< Emitted with bus time spent at nominal bit rate.
    static simsignal_t canBusDataRateTimeSignal;         ///< Emitted with bus time spent at fast FD/XL data bit rate.
    /// @}

  protected:
    /**
     * Initializes bus parameters, per-port vectors, and self-message timers.
     */
    virtual void initialize() override;

    /**
     * Dispatches timer self-messages and incoming port `CanSignal` messages.
     *
     * @param msg Incoming self-message timer or `CanSignal` from a node port.
     */
    virtual void handleMessage(cMessage *msg) override;

    /**
     * Updates the module display string with the current bus phase (`IDLE`,
     * `ARB`, `DATA`, `ERR`, `OVL`, or `IFS`).
     */
    virtual void refreshDisplay() const override;

    /**
     * Destroys the CanBus instance, cancelling/deleting all timers and queued messages.
     */
    virtual ~CanBus();

    /**
     * Transitions the bus to @p nextPhase and emits occupancy signals for the
     * elapsed phase.
     *
     * @param nextPhase Target bus phase.
     */
    void setPhase(BusPhase nextPhase);

    /**
     * Splits a completed `DATA` phase duration into nominal-rate and fast
     * data-rate occupancy signals (`canBusNominalTimeSignal` and
     * `canBusDataRateTimeSignal`).
     *
     * @param dataPhaseDuration Total elapsed time in `BusPhase::DATA`.
     */
    void emitOccupancySplit(simtime_t dataPhaseDuration);

    /**
     * Processes an incoming `CAN_SIG_ARB_BID` from port @p portIdx.
     *
     * @param portIdx Originating port index.
     * @param sig Arbitration bid signal (ownership taken or deleted).
     */
    void handleArbitrationBid(int portIdx, CanSignal *sig);

    /**
     * Applies a `CAN_SIG_PORT_CONFIG` update for port @p portIdx.
     *
     * @param portIdx Originating port index.
     * @param sig Port configuration signal (deleted before return).
     */
    void handlePortConfig(int portIdx, CanSignal *sig);

    /**
     * Processes an incoming error or overload frame signal from port @p portIdx,
     * handling active flag superposition and DATA/ARBITRATION/IFS aborts.
     *
     * @param portIdx Originating port index.
     * @param sig Error or overload signal (deleted before return).
     */
    void handleErrorOrOverloadSignal(int portIdx, CanSignal *sig);

    /**
     * Resolves collected arbitration bids, notifies winners and losers, checks
     * tied-winner collisions and compatibility/timing rules, and schedules frame
     * completion or error aborts.
     */
    void resolveArbitration();

    /**
     * Notifies compatible receivers when a recessive CAN XL `resXL` bit is
     * observed on the wire (form error or protocol exception).
     */
    void handleRecessiveResXl();

    /**
     * Samples ACK pulses for active transmitters at their current sample times
     * and advances `ackObservations`.
     */
    void handleAckSample();

    /**
     * Schedules `ackSampleTimer` for the earliest unresolved transmitter ACK sample.
     */
    void scheduleNextAckSample();

    /**
     * Evaluates resolved `ackObservations` at the ACK slot boundary, retiring
     * passive/non-signalling failed transmitters or aborting the frame.
     *
     * @param rate Nominal bit rate of the active frame.
     * @param bitTime Duration of one nominal bit.
     * @return True if the frame continues toward EOF; false if aborted or deferred.
     */
    bool handleTimedAckDecisions(bps rate, simtime_t bitTime);

    /**
     * Schedules `transmitterBitErrorTimer` for the earliest remaining active winner
     * loop-delay / SSP bit error.
     */
    void scheduleNextTransmitterBitError();

    /**
     * Handles scheduled transmitter bit errors, retiring non-signalling/passive
     * transmitters or aborting the shared transmission.
     */
    void handleTransmitterBitError();

    /**
     * Retires a single co-winning transmitter after a non-aborting error,
     * notifying it and moving it out of `activeWinnerPorts`.
     *
     * @param port Transmitter port index to retire.
     * @param errorType Error type (`CAN_ERR_ACK` or `CAN_ERR_BIT`) to report.
     */
    void retireTransmitter(int port, can::CanErrorType errorType);

    /**
     * Aborts a timed transmission immediately and starts an error frame phase.
     *
     * @param rate Nominal bit rate for the error frame.
     * @param activeFlag True if any detector raises an Active Error Flag.
     * @param detectors Port indices that detected the error.
     * @param ackErrors Subset of ports whose failure was a missing ACK.
     */
    void abortTimedTransmission(bps rate, bool activeFlag, const std::vector<int>& detectors,
        const std::vector<int>& ackErrors = {});

    /**
     * Checks whether any eligible receiver's ACK pulse reaches @p observer at @p time.
     *
     * @param time Observation timestamp.
     * @param observer Observing port index.
     * @param reportContributors Report contributing ports for a transmitter sample.
     * @return True if at least one dominant ACK pulse covers @p time after propagation delay.
     */
    bool isAckDominantAt(simtime_t time, int observer, bool reportContributors = false);

    /**
     * Evaluates frame acknowledgement at the ACK slot boundary and schedules
     * receiver delivery or unacknowledged error handling.
     */
    void handleAckSlot();

    /**
     * Handles a frame that received no valid acknowledgement, notifying the
     * transmitter(s) with `CAN_SIG_ACK_ERROR` and starting error/trailer recovery.
     *
     * @param bitTime Nominal bit duration.
     */
    void finishUnacknowledgedFrame(simtime_t bitTime);

    /**
     * Schedules delivery at local ACK validation time for CAN XL receivers with
     * error signalling disabled.
     *
     * @param eofEnd Expected end time of the frame's EOF field.
     */
    void scheduleXlAckValidation(simtime_t eofEnd);

    /**
     * Schedules per-receiver ACK/EOF trailer validation, delivery, form error,
     * overload, or protocol-exception events.
     *
     * @param acknowledged True if the transmitter saw a valid ACK.
     * @param eofEnd Expected end time of EOF.
     * @param nominalBitTime Nominal bit duration.
     */
    void scheduleReceiverTrailer(bool acknowledged, simtime_t eofEnd, simtime_t nominalBitTime);

    /**
     * Enqueues a single ReceiverTrailerEvent timer at @p at.
     *
     * @param port Target receiver port index.
     * @param action Trailer action to perform.
     * @param at Scheduled simulation time.
     * @param eofEnd End time of EOF (used to compute `remainingFrameDuration`).
     */
    void scheduleReceiverTrailerEvent(int port, ReceiverTrailerAction action, simtime_t at, simtime_t eofEnd);

    /**
     * Executes a fired ReceiverTrailerEvent timer.
     *
     * @param timer Fired timer message (deleted inside).
     * @param event Copied event descriptor.
     */
    void handleReceiverTrailerEvent(cMessage *timer, const ReceiverTrailerEvent& event);

    /**
     * Cancels and cleans up pending receiver trailer events.
     *
     * @param port Specific port index to cancel, or `-1` to cancel all events
     *             associated with `activeFrame`.
     */
    void cancelReceiverTrailerEvents(int port = -1);

    /**
     * Delivers `activeFrame` as `CAN_SIG_DATA_FRAME` to all compatible, error-free
     * receiver ports.
     */
    void deliverDataFrame();

    /**
     * Completes EOF for `activeFrame`, issuing `CAN_SIG_TX_ACKED` and entering IFS
     * (or triggering overload/error on final EOF bit faults).
     */
    void finishDataFrame();

    /**
     * Enters `BusPhase::ERROR_OVERLOAD`, schedules `errorEndTimer`, and broadcasts
     * error or overload notifications to active ports.
     *
     * @param isOverload True for an overload frame; false for an error frame.
     * @param activeFlag True for an active (6-bit dominant) flag; false for passive.
     * @param bitrate Nominal bit rate governing flag and delimiter timing.
     * @param errorType Error type reported to ports.
     * @param detectors Ports flagged as error detectors.
     * @param duringArbitration True if the error occurred during arbitration.
     * @param dominantAfterErrorFlag True if a dominant bit followed a passive flag.
     * @param ackErrorPorts Ports that receive `CAN_SIG_ACK_ERROR` instead of `CAN_SIG_ERROR_FRAME`.
     */
    void startErrorOrOverload(bool isOverload, bool activeFlag, bps bitrate,
        can::CanErrorType errorType = can::CAN_ERR_NONE,
        const std::vector<int>& detectors = {},
        bool duringArbitration = false,
        bool dominantAfterErrorFlag = false,
        const std::vector<int>& ackErrorPorts = {});

    /**
     * Transitions from `BusPhase::ERROR_OVERLOAD` into the 3-bit Intermission (IFS).
     */
    void finishErrorOrOverload();

    /**
     * Enters `BusPhase::IFS` and schedules `ifsTimer`.
     *
     * @param ifsDuration Duration of Intermission (falls back to 3 nominal bits if <= 0).
     */
    void startIfs(simtime_t ifsDuration);

    /**
     * Completes Intermission, transitions to `BusPhase::IDLE`, notifies integrating
     * ports, and broadcasts `CAN_SIG_BUS_IDLE`.
     */
    void finishIfs();

    /**
     * Sends a simple CanSignal control message to port @p portIdx.
     *
     * @param portIdx Target port index.
     * @param type Control signal type to send.
     */
    void sendControlToPort(int portIdx, CanSignalType type);

    /**
     * Sends an error or overload CanSignal with full fault metadata to port @p portIdx.
     *
     * @param portIdx Target port index.
     * @param type Signal type (`CAN_SIG_ERROR_FRAME`, `CAN_SIG_ACK_ERROR`, `CAN_SIG_OVERLOAD_FRAME`, or `CAN_SIG_RX_ERROR_IND`).
     * @param errorType Specific CAN error type.
     * @param isDetector True if @p portIdx is an error detector.
     * @param activeFlag True if the flag is an Active Error Flag.
     * @param duringArbitration True if the error occurred during arbitration.
     * @param dominantAfterErrorFlag True if a dominant bit followed a passive flag.
     */
    void sendErrorControlToPort(int portIdx, CanSignalType type, can::CanErrorType errorType, bool isDetector, bool activeFlag, bool duringArbitration = false, bool dominantAfterErrorFlag = false);

    /**
     * Broadcasts a CanSignal control message to all active connected ports except @p excludePort.
     *
     * @param type Control signal type to broadcast.
     * @param excludePort Port index to skip (-1 broadcasts to all eligible ports).
     */
    void broadcastControl(CanSignalType type, int excludePort = -1);

    /**
     * Checks whether port @p port is eligible to transmit a dominant ACK bit
     * for `activeFrame`.
     *
     * @param port Port index to check.
     * @return True if @p port can acknowledge `activeFrame`.
     */
    bool isEligibleAckReceiver(int port) const;

    /**
     * Checks whether at least one port on the bus is eligible to acknowledge `activeFrame`.
     *
     * @return True if any port satisfies isEligibleAckReceiver().
     */
    bool hasEligibleAckReceiver();

    /**
     * Checks whether a controller capability level supports frame format @p fmt.
     *
     * @param capability Integer-encoded CanControllerCapability (0..3).
     * @param fmt CAN frame format to test.
     * @return True if compatible.
     */
    bool isFormatCompatible(int capability, can::CanFrameFormat fmt) const;

    /**
     * Checks whether port @p portIdx is currently in `activeWinnerPorts`.
     *
     * @param portIdx Port index to check.
     * @return True if @p portIdx is an active winner.
     */
    bool isActiveWinner(int portIdx) const;

    /**
     * Checks whether port @p port is waiting on 11-bit recessive bus integration
     * (protocol exception or bus-off restart).
     *
     * @param port Port index to check.
     * @return True if @p port is actively integrating.
     */
    bool isIntegratingPort(int port) const;

    /**
     * Places port @p port into protocol-exception bus integration starting now.
     *
     * @param port Port index to place in integration.
     */
    void startPortIntegration(int port);

    /**
     * Notifies integrating ports that have observed 11 consecutive recessive
     * bit times (`CAN_SIG_RECESSIVE_SEQ` for Bus-Off, `CAN_SIG_BUS_IDLE` for protocol exception).
     */
    void notifyIntegratingPorts();

    /**
     * Arms `idleRecessiveTimer` for the earliest integrating port completion
     * while the bus is in `BusPhase::IDLE`.
     */
    void armIdleRecessiveTimerIfNeeded();

    /**
     * Cancels and deletes all pending delayed arbitration-lost timers.
     */
    void cancelPendingArbLostTimers();

    /**
     * Computes propagation distance in meters between ports @p portA and @p portB.
     *
     * @param portA First port index.
     * @param portB Second port index.
     * @return Distance from `portPositions`, or `busLength` if positions are unset.
     */
    double getPairPropagationDistance(int portA, int portB) const;

    /**
     * Deletes and clears all pending `CanSignal` bids in `pendingBids`.
     */
    void clearPendingBids();
};

} // namespace physicallayer
} // namespace inet

#endif
