//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ISOTP_H
#define __INET_ISOTP_H

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "inet/common/LayeredProtocolBase.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/transportlayer/isotp/common/IsoTpHeader_m.h"
#include "inet/transportlayer/contract/isotp/IsoTpTag_m.h"

namespace inet {
namespace isotp {

/**
 * ISO 15765-2 (ISO-TP) transport protocol module over CAN, CAN FD, and CAN XL.
 *
 * Segments upper-layer SDUs exceeding a single CAN frame into First Frame (FF)
 * and Consecutive Frame (CF) sequences governed by receiver Flow Control (FC)
 * parameters (`BS`, `STmin`, `N_Bs`, `N_Cr`, `N_WFTmax`), reassembles incoming
 * PDUs, and passes through non-ISO-TP CAN frames transparently.
 */
class INET_API IsoTp : public LayeredProtocolBase, public cListener
{
  protected:
    /**
     * Transmitter segmentation state machine states.
     */
    enum class TxState {
        IDLE,    ///< No segmented transmission in progress.
        WAIT_FC, ///< Waiting for a Flow Control (FC) frame from the receiver.
        SEND_CF  ///< Sending Consecutive Frames spaced by STmin.
    };

    /**
     * Receiver reassembly state machine states.
     */
    enum class RxState {
        IDLE,   ///< No segmented reception in progress.
        WAIT_CF ///< Reassembling Consecutive Frames for an active First Frame.
    };

    /// @name Configuration parameters
    /// @{
    can::CanFrameFormat frameFormat = can::CAN_CBFF; ///< CAN frame format for outgoing PDUs.
    bool brs = false;                                ///< Enable CAN FD Bit Rate Switch on outgoing PDUs.
    uint32_t defaultTxCanId = 0x7E0;                 ///< Default CAN ID for outgoing ISO-TP frames.
    uint32_t defaultRxCanId = 0x7E8;                 ///< Default CAN ID monitored for incoming ISO-TP frames.
    int txDl = 8;                                    ///< Maximum CAN payload length (`TX_DL`) in bytes.
    bool extendedAddressing = false;                 ///< Use ISO 15765-2 extended addressing (1-byte target address).
    uint8_t targetAddress = 0;                       ///< Local/default extended addressing byte (`N_TA`).
    bool paddingEnabled = true;                      ///< Pad short frames up to valid CAN/CAN FD DLC lengths.
    uint8_t paddingByte = 0xCC;                      ///< Byte value used for padding unused frame bytes.
    uint8_t blockSize = 0;                           ///< Advertised Flow Control Block Size (`BS`, 0 = unlimited).
    uint8_t stMin = 0;                               ///< Advertised Flow Control Separation Time Minimum (`STmin`).
    int nWftMax = 3;                                 ///< Maximum consecutive FC Wait frames tolerated (`N_WFTmax`).
    uint32_t rxMaxBufferSize = 65535;                ///< Maximum reassembly buffer size in bytes.
    int rxFcWaitCount = 0;                           ///< Number of FC Wait frames emitted before CTS on incoming FF.
    simtime_t rxFcWaitInterval = SimTime(2, SIMTIME_MS); ///< Delay between consecutive receiver-generated FC Wait frames.
    simtime_t nAsTimeout = SimTime(1, SIMTIME_S);    ///< Local data frame confirmation timeout.
    simtime_t nArTimeout = SimTime(1, SIMTIME_S);    ///< Local CTS confirmation timeout.
    simtime_t nBsTimeout = SimTime(1, SIMTIME_S);    ///< Timeout waiting for Flow Control (`N_Bs`).
    simtime_t nCrTimeout = SimTime(1, SIMTIME_S);    ///< Timeout waiting for next Consecutive Frame (`N_Cr`).
    std::string interfaceName;                       ///< Target CAN interface name (empty for default).
    int interfaceId = -1;                            ///< Resolved interface ID (-1 if unset).
    /// @}

    /// @name Transmitter state
    /// @{
    TxState txState = TxState::IDLE;                 ///< Current transmitter state.
    std::deque<Packet *> txPendingQueue;             ///< Queued upper-layer SDUs awaiting transmission.
    std::vector<uint8_t> txBuf;                      ///< Byte buffer of the SDU currently being transmitted.
    size_t txOffset = 0;                             ///< Next byte offset in `txBuf` to transmit.
    uint32_t activeTxCanId = 0;                      ///< CAN ID used for the active transmission.
    uint32_t activeRxCanId = 0;                      ///< CAN ID expected for Flow Control replies to active TX.
    bool activeTxExtAddr = false;                    ///< Extended addressing flag for the active TX.
    uint8_t activeTxTargetAddr = 0;                  ///< Target address byte for the active TX.
    uint8_t txSn = 1;                                ///< Next Consecutive Frame sequence number (0..15).
    uint8_t txRemoteBs = 0;                          ///< Remote peer's advertised Block Size (0 = unlimited).
    int txCfSentInBlock = 0;                         ///< Consecutive Frames sent in the current block.
    simtime_t txStMinDelay = SIMTIME_ZERO;           ///< Decoded STmin delay requested by the remote peer.
    long txConfirmationTreeId = -1;                 ///< Frame awaiting CAN transmission confirmation.
    bool txConfirmationIsCf = false;                 ///< Pending confirmation belongs to a CF.
    bool haveCfCompletion = false;                   ///< A preceding CF has completed in this transfer.
    simtime_t lastCfCompletion = SIMTIME_ZERO;       ///< Completion time of the preceding CF.
    int txWaitCount = 0;                             ///< Number of FC Wait frames received during current wait.
    /// @}

    /// @name Receiver state
    /// @{
    RxState rxState = RxState::IDLE;                 ///< Current receiver state.
    std::vector<uint8_t> rxBuf;                      ///< Reassembly buffer for incoming multi-frame SDU.
    uint32_t rxExpectedLen = 0;                      ///< Total expected SDU length announced by First Frame.
    uint8_t rxExpectedSn = 1;                        ///< Expected sequence number for the next CF (0..15).
    int rxCfInBlock = 0;                             ///< Consecutive Frames received in the current block.
    int rxPendingWaits = 0;                          ///< Remaining scheduled FC Wait frames before sending CTS.
    uint32_t rxActiveCanId = 0;                      ///< Source CAN ID of the active incoming multi-frame SDU.
    long rxConfirmationTreeId = -1;                 ///< CTS awaiting CAN transmission confirmation.
    uint32_t rxReplyCanId = 0;                       ///< CAN ID used to send Flow Control frames for active RX.
    /// @}

    /// @name Timers and signals
    /// Timers are created in initialize(), cancelled in stop/crash, and deleted in ~IsoTp().
    /// @{
    cMessage *stMinTimer = nullptr;                  ///< Schedules the next Consecutive Frame after `txStMinDelay`.
    cMessage *nBsTimer = nullptr;                    ///< Guards local transmission, then peer Flow Control.
    cMessage *nCrTimer = nullptr;                    ///< Guards local CTS, then the next peer Consecutive Frame.
    cMessage *rxWaitTimer = nullptr;                 ///< Schedules receiver-side FC Wait / CTS emissions.

    cModule *signalHost = nullptr;                  ///< Node receiving CAN completion signals.
    static simsignal_t canTransmissionConfirmedSignal;
    static simsignal_t isotpErrorSignal;             ///< Signal emitted with IsoTpResult code on protocol error.
    /// @}

  protected:
    /**
     * Returns the number of initialization stages required by IsoTp.
     *
     * @return Total initialization stage count (`NUM_INIT_STAGES`).
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Initializes configuration parameters, timers, interface lookup, and
     * protocol registrations.
     *
     * @param stage Current initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Returns whether @p stage is the transport-layer initialization stage.
     *
     * @param stage Initialization stage index.
     * @return True if @p stage equals `INITSTAGE_TRANSPORT_LAYER`.
     */
    virtual bool isInitializeStage(int stage) const override { return stage == INITSTAGE_TRANSPORT_LAYER; }

    /**
     * Returns whether @p stage is the transport-layer start stage.
     *
     * @param stage Lifecycle stage index.
     * @return True if @p stage equals `ModuleStartOperation::STAGE_TRANSPORT_LAYER`.
     */
    virtual bool isModuleStartStage(int stage) const override { return stage == ModuleStartOperation::STAGE_TRANSPORT_LAYER; }

    /**
     * Returns whether @p stage is the transport-layer stop stage.
     *
     * @param stage Lifecycle stage index.
     * @return True if @p stage equals `ModuleStopOperation::STAGE_TRANSPORT_LAYER`.
     */
    virtual bool isModuleStopStage(int stage) const override { return stage == ModuleStopOperation::STAGE_TRANSPORT_LAYER; }

    /**
     * Checks whether @p message arrived from the upper layer.
     *
     * @param message Message to check.
     * @return True if arrived on `upperLayerIn`.
     */
    virtual bool isUpperMessage(cMessage *message) const override;

    /**
     * Checks whether @p message arrived from the lower CAN layer.
     *
     * @param message Message to check.
     * @return True if arrived on `lowerLayerIn`.
     */
    virtual bool isLowerMessage(cMessage *message) const override;

    /**
     * Handles an upper-layer SDU or pass-through CAN request packet.
     *
     * @param packet Upper-layer packet to transmit or pass through.
     */
    virtual void handleUpperPacket(Packet *packet) override;

    /**
     * Handles an incoming CAN frame from the lower layer, dispatching ISO-TP
     * PDUs or passing non-ISO-TP frames upward.
     *
     * @param packet Received lower-layer packet.
     */
    virtual void handleLowerPacket(Packet *packet) override;

    /**
     * Dispatches self-message timers (`stMinTimer`, `nBsTimer`, `nCrTimer`, `rxWaitTimer`).
     *
     * @param message Timer self-message.
     */
    virtual void handleSelfMessage(cMessage *message) override;

    /**
     * Resets queues and state machines when starting the module.
     *
     * @param operation Lifecycle start operation context.
     */
    virtual void handleStartOperation(LifecycleOperation *operation) override;

    /**
     * Clears pending TX packets and resets TX/RX state machines on stop.
     *
     * @param operation Lifecycle stop operation context.
     */
    virtual void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Clears pending TX packets and resets TX/RX state machines on crash.
     *
     * @param operation Lifecycle crash operation context.
     */
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

    /**
     * Starts transmitting the next upper-layer SDU as a Single Frame or First Frame.
     *
     * @param packet Upper-layer SDU packet to transmit (ownership transferred).
     */
    void startNextTx(Packet *packet);

    /**
     * Wraps an ISO-TP header and payload into a CAN packet, applies padding and
     * tags, and sends it to the lower layer.
     *
     * @param canId Target CAN identifier.
     * @param hdr Constructed IsoTpHeader chunk.
     * @param data Payload bytes following the ISO-TP header.
     */
    long sendCanPdu(uint32_t canId, const Ptr<IsoTpHeader>& hdr, const std::vector<uint8_t>& data);

    /**
     * Sends the next Consecutive Frame (CF) for the active segmented transmission.
     */
    void sendNextCf();
    void scheduleNextCf();
    virtual void receiveSignal(cComponent *source, simsignal_t signal, intval_t value, cObject *details) override;

    /**
     * Sends an ISO-TP Flow Control (FC) frame with the configured `blockSize`
     * and `stMin`.
     *
     * @param canId Destination CAN identifier for the FC frame.
     * @param fs Flow status (`ISOTP_FS_CTS`, `ISOTP_FS_WAIT`, or `ISOTP_FS_OVFLW`).
     */
    long sendFlowControl(uint32_t canId, IsoTpFlowStatus fs);

    /**
     * Processes a received Single Frame (SF) and delivers its SDU upward.
     *
     * @param hdr Parsed ISO-TP SF header.
     * @param payload Payload bytes following the header.
     * @param canId Source CAN identifier.
     */
    void handleIncomingSf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId);

    /**
     * Processes a received First Frame (FF), validates buffer capacity, and
     * initiates Flow Control responses.
     *
     * @param hdr Parsed ISO-TP FF header.
     * @param payload Initial SDU bytes carried in the FF.
     * @param canId Source CAN identifier.
     */
    void handleIncomingFf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId);

    /**
     * Processes a received Consecutive Frame (CF), checks sequence numbers,
     * requests subsequent blocks, and delivers completed SDUs.
     *
     * @param hdr Parsed ISO-TP CF header.
     * @param payload Payload bytes carried in the CF.
     * @param canId Source CAN identifier.
     */
    void handleIncomingCf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId);

    /**
     * Processes a received Flow Control (FC) frame during segmented transmission.
     *
     * @param hdr Parsed ISO-TP FC header.
     * @param canId Source CAN identifier.
     */
    void handleIncomingFc(const Ptr<const IsoTpHeader>& hdr, uint32_t canId);

    /**
     * Packages a reassembled SDU with IsoTpInd metadata and sends it to the upper layer.
     *
     * @param data Reassembled SDU payload bytes.
     * @param canId Source CAN identifier.
     * @param extAddr True if extended addressing was used.
     * @param ta Extended addressing target address byte.
     */
    void deliverSdu(const std::vector<uint8_t>& data, uint32_t canId, bool extAddr, uint8_t ta);

    /**
     * Emits an ISO-TP protocol error signal.
     *
     * @param result ISO 15765-2 error/result code.
     * @param canId Associated CAN identifier.
     */
    void reportError(IsoTpResult result, uint32_t canId);

    /**
     * Resets transmitter state and cancels active TX timers.
     *
     * @param drainQueue True to immediately start the next queued SDU if operational.
     */
    void resetTx(bool drainQueue = true);

    /**
     * Deletes and clears all packets in `txPendingQueue`.
     */
    void clearTxQueue();

    /**
     * Resets receiver state and cancels active RX timers.
     */
    void resetRx();

    /**
     * Rounds a raw CAN PDU byte length up to a valid DLC length for the
     * configured `frameFormat` (applying `paddingEnabled` when <= 8 bytes).
     *
     * @param rawLen Unpadded PDU length in bytes (header + payload).
     * @return Valid CAN/CAN FD/CAN XL frame payload length in bytes.
     */
    int roundToValidCanLength(int rawLen) const;

    /**
     * Decodes an ISO 15765-2 `STmin` byte into a simulation time duration.
     *
     * Values `0x00..0x7F` encode 0..127 ms, `0xF1..0xF9` encode 100..900 us,
     * and reserved values default to 127 ms.
     *
     * @param stMinByte Raw encoded STmin byte.
     * @return Decoded minimum separation time.
     */
    static simtime_t decodeStMin(uint8_t stMinByte);

  public:
    /**
     * Constructs an IsoTp module instance.
     */
    IsoTp() {}

    /**
     * Destroys the IsoTp module, clearing queued packets and deleting timers.
     */
    virtual ~IsoTp();
};

} // namespace isotp
} // namespace inet

#endif
