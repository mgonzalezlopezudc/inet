//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANMAC_H
#define __INET_CANMAC_H

#include <deque>
#include <map>
#include <utility>

#include "inet/linklayer/base/MacProtocolBase.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/linklayer/can/mac/CanAcceptanceFilter.h"
#include "inet/linklayer/contract/IMacProtocol.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"
#include "inet/queueing/contract/IActivePacketSink.h"

namespace inet {
namespace can {

/**
 * Controller Area Network (CAN) MAC sublayer module implementing CSMA/CR
 * arbitration, hardware acceptance filtering, loopback modes, and
 * ISO 11898-1:2024 Clause 8.1.4 error confinement (TEC/REC state machine).
 *
 * Coordinates frame bidding and error signalling with CanPhy/CanBus, pulls
 * prioritized frames from an upper transmit queue via IActivePacketSink, and
 * optionally buffers received frames in a bounded RX queue drained at
 * `rxDrainInterval`.
 */
class INET_API CanMac : public MacProtocolBase, public IMacProtocol, public queueing::IActivePacketSink
{
  protected:
    /**
     * MAC transmitter state machine states.
     */
    enum class MacTxState {
        IDLE,             ///< No active transmission or arbitration bid.
        BIDDING,          ///< Arbitration bid submitted to the bus; awaiting ARB_WON/ARB_LOST/ARB_DEFERRED.
        TRANSMITTING,     ///< Arbitration won; active frame is being transmitted on the bus.
        WAITING_BUS_IDLE  ///< Arbitration lost or transmission failed; waiting for CAN_SIG_BUS_IDLE.
    };

    /**
     * Configured CAN controller protocol capability level.
     */
    enum class CanControllerCapability {
        CAN_CLASSIC = 0,     ///< Classical CAN only (raises form error on FD/XL FDF=1).
        CAN_FD_TOLERANT = 1, ///< Classical CAN controller that enters protocol exception on FD/XL frames.
        CAN_FD = 2,          ///< Supports Classical CAN and CAN FD (protocol exception or form error on XL).
        CAN_XL = 3           ///< Supports Classical CAN, CAN FD, and CAN XL.
    };

    /**
     * Controller loopback operating mode.
     */
    enum class LoopbackMode {
        NONE,     ///< Normal bus transmission without self-reception.
        INTERNAL, ///< Loop outgoing frames directly back to upper layer without touching the bus.
        EXTERNAL  ///< Transmit on the bus and also deliver acknowledged frames locally.
    };

    /// @name Configuration and mode state
    /// @{
    bps bitrate = bps(500000);                                         ///< Nominal CAN bit rate.
    int retransmissionLimit = -1;                                      ///< Max retransmission errors before dropping (-1 = unlimited, 0 = one-shot).
    int transmissionErrors = 0;                                        ///< Consecutive transmission error count for current frame.
    bool restrictedOperation = false;                                  ///< Restricted operation mode (passive reception, no active TX/ACK/error flags).
    bool errorSignalling = true;                                       ///< Enable error signalling (may be disabled only in CAN XL mode).
    bool protocolExceptionHandling = true;                             ///< Enter protocol exception integration rather than form error on unsupported/reserved frames.
    bool automaticBusOffRestart = true;                                ///< Automatically request 128x11-bit recessive bus-off recovery sequence.
    bool busOffRestartRequested = false;                               ///< True when bus-off recovery monitoring is armed.
    bool reselectOnRetry = true;                                       ///< Re-peek highest-priority queued packet on each arbitration retry.
    LoopbackMode loopbackMode = LoopbackMode::NONE;                    ///< Configured loopback mode.
    CanControllerCapability controllerCapability = CanControllerCapability::CAN_XL; ///< Configured controller frame format capability.
    bool listenOnlyMode = false;                                       ///< Bus monitoring mode (no TX, ACK, or active error flags).
    int rxBufferCapacity = 0;                                          ///< Bounded RX FIFO capacity in frames (<= 0 delivers immediately).
    simtime_t rxDrainInterval = SIMTIME_ZERO;                          ///< Interval between draining frames from `rxBuffer` to upper layer.
    bool rxOverwriteOldest = false;                                    ///< True to overwrite oldest buffered frame on RX overflow; false drops newest.
    CanAcceptanceFilter acceptanceFilter;                              ///< Hardware acceptance filter applied to received frames.
    /// @}

    /// @name Runtime TX/RX state
    /// @{
    MacTxState txState = MacTxState::IDLE;                             ///< Current MAC transmitter state.
    bool busBusy = false;                                              ///< Tracked bus busy state.
    long biddingQueuePacketId = -1;                                    ///< Queue packet ID currently bidding under `reselectOnRetry` (-1 if none).
    simtime_t currentFrameStartTime = SIMTIME_ZERO;                    ///< Timestamp of first transmission attempt for the active frame.
    int currentFrameAttempts = 0;                                      ///< Total arbitration attempts made for the active frame.
    std::map<long, std::pair<simtime_t, int>> txAttemptInfo;           ///< Per-packet `(firstAttemptTime, attemptCount)` tracking across retries.
    std::deque<Packet *> rxBuffer;                                     ///< Bounded RX buffer when `rxBufferCapacity > 0`.
    cMessage *rxDrainTimer = nullptr;                                  ///< Self-message driving `rxBuffer` draining.
    /// @}

    /// @name ISO 11898-1:2024 Clause 8.1.4 error confinement state
    /// @{
    int tec = 0;                                                       ///< Transmit Error Counter (TEC).
    int rec = 0;                                                       ///< Receive Error Counter (REC).
    int busOffRecessiveSeqCount = 0;                                   ///< Count of 11-bit recessive sequences observed during bus-off recovery.
    CanErrorState errorState = CAN_ERROR_ACTIVE;                       ///< Current fault confinement state (Error Active, Error Passive, Bus Off).
    bool pendingSuspendTransmission = false;                           ///< Arm 8-bit Suspend Transmission after next BUS_IDLE when Error Passive.
    bool inSuspendTransmission = false;                                ///< True while waiting out 8-bit Suspend Transmission period.
    bool localRxErrorReported = false;                                 ///< Suppresses duplicate REC increment when local RX error triggers bus error frame.
    bool currentTxRequestedEsi = false;                                ///< Explicit ESI flag requested by upper layer for the current CAN FD frame.
    cMessage *suspendTimer = nullptr;                                  ///< Self-message ending 8-bit Suspend Transmission.
    /// @}

    /// @name Statistics signals
    /// @{
    static simsignal_t canArbitrationLostSignal;                       ///< Emitted (1) when an arbitration bid loses to a higher-priority frame.
    static simsignal_t canArbitrationAttemptSignal;                    ///< Emitted (1) on each arbitration bid submitted.
    static simsignal_t canArbitrationWonSignal;                        ///< Emitted (1) when an arbitration bid wins the bus.
    static simsignal_t canTxDelaySignal;                               ///< Emitted with queueing-to-ACK latency upon successful transmission.
    static simsignal_t canRetransmissionsSignal;                       ///< Emitted (1) on each retry attempt after an initial failure.
    static simsignal_t canTransmissionConfirmedSignal;                 ///< Tree ID after acknowledgement or internal loopback.
    static simsignal_t canPayloadBytesSentSignal;                      ///< Emitted with payload byte length upon successful transmission.
    static simsignal_t canErrorStateChangedSignal;                     ///< Emitted with new CanErrorState value on state transitions.
    static simsignal_t canTecChangedSignal;                            ///< Emitted with updated TEC value.
    static simsignal_t canRecChangedSignal;                            ///< Emitted with updated REC value.
    static simsignal_t canFrameDroppedSignal;                          ///< Emitted with dropped Packet and PacketDropDetails.
    static simsignal_t canTxAbortedSignal;                             ///< Emitted with aborted Packet when transmission fails before ACK.
    static simsignal_t canRxBufferOverflowSignal;                      ///< Emitted with incoming Packet when `rxBuffer` overflows.
    /// @}

  protected:
    /**
     * Returns the number of initialization stages required by CanMac.
     *
     * @return Total initialization stage count (`NUM_INIT_STAGES`).
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Initializes parameters, acceptance filter, timers, service registration,
     * and initial PHY port configuration.
     *
     * @param stage Current initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Configures the associated NetworkInterface entry (bitrate, MTU, broadcast/multicast flags).
     */
    virtual void configureNetworkInterface() override;

    /**
     * Handles an upper-layer packet pushed directly without a transmit queue.
     *
     * @param packet Upper-layer packet to transmit or drop.
     */
    virtual void handleUpperPacket(Packet *packet) override;

    /**
     * Processes CanSignal control and data indications received from CanPhy.
     *
     * @param message Incoming CanSignal message.
     */
    virtual void handleLowerMessage(cMessage *message) override;

    /**
     * Handles `suspendTimer` and `rxDrainTimer` self-messages.
     *
     * @param message Self-message timer event.
     */
    virtual void handleSelfMessage(cMessage *message) override;

    /**
     * Rejoins the CAN bus and resumes arbitration when the interface comes up.
     *
     * @param operation Lifecycle start operation context.
     */
    virtual void handleStartOperation(LifecycleOperation *operation) override;

    /**
     * Withdraws from the CAN bus, cancels timers, and clears buffers on stop.
     *
     * @param operation Lifecycle stop operation context.
     */
    virtual void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Withdraws from the CAN bus, cancels timers, and clears buffers on crash.
     *
     * @param operation Lifecycle crash operation context.
     */
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

    /**
     * Updates the module display string with current error state, TEC, and REC.
     */
    virtual void refreshDisplay() const override;

    /**
     * Submits a CAN arbitration bid (or performs internal loopback) if the MAC,
     * bus, and error confinement state allow transmission.
     */
    void tryStartArbitration();

    /**
     * Encapsulates an upper-layer packet by converting its CanReq tag into a
     * prepended CanFrameHeader chunk and validating controller capabilities.
     *
     * @param packet Packet to encapsulate in place.
     */
    void encapsulate(Packet *packet);

    /**
     * Processes a received or looped-back CAN frame, applying acceptance
     * filtering, attaching CanInd metadata, and forwarding or buffering upward.
     *
     * @param frame Received CAN packet (still carrying CanFrameHeader).
     * @param rxBitrate Effective data-phase bit rate of the received frame.
     * @param isLoopback True if the frame originated from local loopback.
     */
    void handleReceivedFrame(Packet *frame, bps rxBitrate, bool isLoopback = false);

    /**
     * Creates and sends a CanSignal control/bid message to CanPhy.
     *
     * @param type Signal type to send.
     * @param encapsulated Optional encapsulated CAN packet (for arbitration bids).
     */
    void sendSignalToPhy(physicallayer::CanSignalType type, Packet *encapsulated = nullptr);

    /**
     * Sends the current MAC capability, error state, and mode flags to CanBus
     * via `CAN_SIG_PORT_CONFIG`.
     */
    void sendPortConfig();

    /**
     * Pulls the bidding packet (matching `biddingQueuePacketId` if set) from `txQueue`.
     *
     * @return Pulled Packet pointer, or nullptr if unavailable.
     */
    Packet *pullBiddingPacketFromQueue();

    /**
     * Deletes and clears all buffered frames in `rxBuffer`.
     */
    void clearRxBuffer();

    /**
     * Parses a controller capability string (`"canClassic"`, `"canFdTolerant"`,
     * `"canFd"`, `"canXl"`).
     *
     * @param str Capability configuration string.
     * @return Parsed CanControllerCapability enumerator.
     */
    static CanControllerCapability parseControllerCapability(const char *str);

    /**
     * Parses a loopback mode string (`"none"`, `"internal"`, `"external"`).
     *
     * @param str Loopback mode configuration string.
     * @return Parsed LoopbackMode enumerator.
     */
    static LoopbackMode parseLoopbackMode(const char *str);

    /**
     * Handles a failed or aborted transmission, updating TEC, error state, and
     * retransmission limits.
     *
     * @param signal Failure signal (`CAN_SIG_ACK_ERROR` or `CAN_SIG_ERROR_FRAME`) from the bus.
     */
    void finishFailedTransmission(const physicallayer::CanSignal& signal);

    /**
     * Updates TEC on a transmission error according to ISO 11898-1:2024 Clause 8.1.4.2 c).
     *
     * @param isAckError True if the failure was an ACK error.
     * @param errorType Specific CAN error type reported.
     * @param duringArbitration True if the error occurred during arbitration.
     * @param dominantAfterErrorFlag True if a dominant bit followed a passive error flag.
     */
    void onTxError(bool isAckError, CanErrorType errorType, bool duringArbitration, bool dominantAfterErrorFlag);

    /**
     * Decrements TEC on successful transmission and arms Suspend Transmission
     * if currently Error Passive.
     */
    void onTxSuccess();

    /**
     * Increments REC on a reception error per ISO 11898-1:2024 Clause 8.1.4.2.
     *
     * @param dominantAfterErrorFlag True if a dominant bit was seen right after the error flag (+8 vs +1).
     */
    void onRxError(bool dominantAfterErrorFlag = false);

    /**
     * Decrements REC (or clamps from >127 to 127) on a valid frame reception.
     */
    void onRxSuccess();

    /**
     * Recomputes `errorState` from `tec` and `rec`, emits state-change signals,
     * notifies CanBus, and handles Bus-Off cleanup.
     */
    void updateErrorState();

  public:
    /**
     * Constructs a CanMac instance.
     */
    CanMac();

    /**
     * Destroys the CanMac instance, deleting timers and buffered RX packets.
     */
    virtual ~CanMac();

    /// @name IActivePacketSink interface
    /// @{
    /**
     * Returns the passive packet source (`txQueue`) connected to @p gate.
     *
     * @param gate Input gate queried by the active sink framework.
     * @return `txQueue` if @p gate is `upperLayerIn`, otherwise nullptr.
     */
    virtual queueing::IPassivePacketSource *getProvider(const cGate *gate) override;

    /**
     * Notifies the MAC that packets have become available in `txQueue`.
     *
     * @param gate Input gate whose pull readiness changed.
     */
    virtual void handleCanPullPacketChanged(const cGate *gate) override;

    /**
     * Notification hook invoked after a pulled packet finishes processing.
     *
     * @param packet Processed packet.
     * @param gate Input gate associated with the pull.
     * @param successful True if processing succeeded.
     */
    virtual void handlePullPacketProcessed(Packet *packet, const cGate *gate, bool successful) override;
    /// @}
};

} // namespace can
} // namespace inet

#endif
