//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANAPP_H
#define __INET_CANAPP_H

#include <cstdint>
#include <set>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/clock/ClockUserModuleMixin.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"

namespace inet {

extern template class ClockUserModuleMixin<ApplicationBase>;

namespace can {

/**
 * Configurable CAN / ISO-TP traffic generator and sink application.
 *
 * Generates periodic or sporadic Classical CAN, CAN FD, CAN XL, or ISO-TP
 * messages with selectable payload patterns, freshness counters, deadline
 * monitoring, and optional automatic RTR replies.
 */
class INET_API CanApp : public ClockUserModuleMixin<ApplicationBase>
{
  protected:
    /**
     * Transmission scheduling mode.
     */
    enum class TrafficMode {
        PERIODIC, ///< Fixed base period with optional release jitter.
        SPORADIC  ///< Minimum inter-arrival time plus random/configured interval.
    };

    /**
     * Payload byte pattern generated for transmitted frames.
     */
    enum class PayloadPattern {
        CONSTANT,            ///< Repeat `fillByte` across all payload bytes.
        ALTERNATING,         ///< Alternating `0xAA` and `0x55` bytes.
        WORST_CASE_STUFFING, ///< Bit pattern maximizing dynamic CAN bit stuffing.
        COUNTER,             ///< Incrementing byte sequence seeded by `numSent`.
        PRBS                 ///< 16-bit LFSR pseudo-random bit sequence.
    };

    CanFrameFormat frameFormat = CAN_CBFF;               ///< Configured CAN frame format.
    uint32_t canId = 0x100;                              ///< CAN identifier for outgoing frames and RTR matching.
    bool rtr = false;                                    ///< Transmit Remote Transmission Request frames by default.
    bool brs = false;                                    ///< Enable Bit Rate Switch for CAN FD frames.
    bool sec = false;                                    ///< Enable Simple Extended Content flag for CAN XL frames.
    uint8_t vcid = 0;                                    ///< CAN XL Virtual CAN Network ID.
    uint8_t sdt = 0;                                     ///< CAN XL SDU Type.
    uint32_t af = 0;                                     ///< CAN XL Acceptance Field.
    int payloadLength = 8;                               ///< Payload length in bytes.
    uint8_t fillByte = 0xAA;                             ///< Fill byte used by `PayloadPattern::CONSTANT`.
    PayloadPattern payloadPattern = PayloadPattern::CONSTANT; ///< Active payload generation pattern.
    bool includeFreshnessCounter = false;                ///< Embed 16-bit (or 8-bit) sequence counter in trailing payload bytes.
    int explicitDlc = -1;                                ///< Explicit DLC override (-1 derives DLC from payload length).
    TrafficMode trafficMode = TrafficMode::PERIODIC;     ///< Active traffic scheduling mode.
    clocktime_t startTime = -1;                          ///< Clock time to start sending (< 0 disables transmission).
    clocktime_t stopTime = -1;                           ///< Clock time to stop sending (< 0 means no stop time).
    clocktime_t minInterArrivalTime = 0;                 ///< Minimum inter-arrival delay in sporadic traffic mode.
    simtime_t deadline = -1;                             ///< End-to-end latency threshold (< 0 disables deadline checks).
    clocktime_t rtrReplyDelay = 0;                       ///< Delay before replying to a matching RTR frame.
    clocktime_t nextPeriodicBaseTime = 0;                ///< Unjittered reference timestamp for the next periodic send.
    int sendCount = 0;                                   ///< Maximum number of frames to send (<= 0 for unlimited).
    int numSent = 0;                                     ///< Number of frames transmitted so far.
    int numReceived = 0;                                 ///< Number of frames/SDUs received so far.
    uint16_t prbsState = 0xACE1U;                        ///< 16-bit LFSR state for `PayloadPattern::PRBS`.
    bool receiveEnabled = true;                          ///< Whether to register protocol reception on `socketIn`.
    bool autoReplyRtr = false;                           ///< Automatically respond to matching Classical CAN RTR frames.
    bool useIsoTp = false;                               ///< Send/receive via ISO-TP instead of raw CAN.
    uint32_t isotpRxCanId = 0x7E8;                       ///< Expected ISO-TP flow-control/response CAN ID.
    bool isotpExtendedAddressing = false;                ///< Enable ISO-TP extended addressing.
    uint8_t isotpTargetAddress = 0;                      ///< ISO-TP target address byte when extended addressing is enabled.
    std::string interfaceName;                           ///< Target CAN interface name (empty for default routing).
    int interfaceId = -1;                                ///< Resolved interface ID from IInterfaceTable (-1 if unset).

    ClockEvent *sendTimer = nullptr;                     ///< Self-event scheduling the next frame transmission.
    std::set<ClockEvent *> pendingRtrTimers;             ///< Active delayed RTR reply timers.

    static simsignal_t packetSentSignal;                 ///< Signal emitted with each transmitted Packet.
    static simsignal_t packetReceivedSignal;             ///< Signal emitted with each received Packet.
    static simsignal_t canDeadlineMissedSignal;          ///< Signal emitted with latency when reception exceeds `deadline`.

  protected:
    /**
     * Returns the number of initialization stages required by CanApp.
     *
     * @return Total initialization stage count (`NUM_INIT_STAGES`).
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Initializes module parameters, timers, interface lookup, and protocol
     * registration across initialization stages.
     *
     * @param stage Current initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Handles timer events and incoming CAN/ISO-TP packets while the node is up.
     *
     * @param msg Incoming self-event or packet message.
     */
    virtual void handleMessageWhenUp(cMessage *msg) override;

    /**
     * Starts traffic generation when the node enters the operational state.
     *
     * @param operation Lifecycle start operation context.
     */
    virtual void handleStartOperation(LifecycleOperation *operation) override;

    /**
     * Cancels scheduled send and RTR timers on orderly node shutdown.
     *
     * @param operation Lifecycle stop operation context.
     */
    virtual void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Cancels scheduled send and RTR timers immediately on node crash.
     *
     * @param operation Lifecycle crash operation context.
     */
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

    /**
     * Schedules the next frame transmission according to `trafficMode`,
     * `sendCount`, and `stopTime`.
     */
    virtual void scheduleNextSend();

    /**
     * Builds and sends a CAN frame or ISO-TP SDU with optional parameter overrides.
     *
     * @param overrideRtr True to use @p rtrVal instead of the configured `rtr` flag.
     * @param rtrVal Override RTR flag value when @p overrideRtr is true.
     * @param overrideLen Payload length override in bytes (-1 uses `payloadLength`).
     * @param overrideDlc Explicit DLC override (-1 uses configured/derived DLC).
     * @param overrideFormat Cast CanFrameFormat override (-1 uses `frameFormat`).
     */
    virtual void sendCanFrame(bool overrideRtr, bool rtrVal, int overrideLen = -1, int overrideDlc = -1, int overrideFormat = -1);

    /**
     * Generates payload bytes using the active `payloadPattern` and optional
     * freshness counter.
     *
     * @param len Number of payload bytes to generate.
     * @param fmt Target CAN frame format.
     * @param dlc Effective DLC for worst-case stuffing calculation.
     * @return Generated payload byte vector.
     */
    virtual std::vector<uint8_t> buildPayloadBytes(uint16_t len, CanFrameFormat fmt, uint16_t dlc);

    /**
     * Cancels and deletes all pending delayed RTR reply timers.
     */
    virtual void cancelPendingRtrTimers();

    /**
     * Parses a CAN frame format string (`"cbff"`, `"ceff"`, `"fbff"`, `"feff"`, `"xl"`).
     *
     * @param str Frame format configuration string.
     * @return Parsed CanFrameFormat enumerator.
     */
    static CanFrameFormat parseFrameFormat(const char *str);

    /**
     * Parses a payload pattern string (`"constant"`, `"alternating"`,
     * `"worstCaseStuffing"`, `"counter"`, `"prbs"`).
     *
     * @param str Payload pattern configuration string.
     * @return Parsed PayloadPattern enumerator.
     */
    static PayloadPattern parsePayloadPattern(const char *str);

    /**
     * Parses a traffic mode string (`"periodic"` or `"sporadic"`).
     *
     * @param str Traffic mode configuration string.
     * @return Parsed TrafficMode enumerator.
     */
    static TrafficMode parseTrafficMode(const char *str);

  public:
    /**
     * Constructs a CanApp instance.
     */
    CanApp() {}

    /**
     * Destroys the CanApp instance and cancels/deletes owned timers.
     */
    virtual ~CanApp();
};

} // namespace can
} // namespace inet

#endif
