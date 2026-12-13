//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYDEMOAPP_H
#define __INET_FLEXRAYDEMOAPP_H

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/flexray/FlexRayApplicationEvent.h"
#include "inet/applications/flexray/FlexRayApplicationIdentity.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/flexray/FlexRayClusterConfiguration.h"
#include "inet/linklayer/flexray/FlexRayCommandReq_m.h"
#include "inet/linklayer/flexray/FlexRayReq_m.h"

namespace inet::flexray {

/**
 * Demonstration FlexRay host application supporting wakeup, startup, and stream traffic.
 *
 * Configures controller wakeup channels, transitions the FlexRay controller to
 * run mode, writes periodic or sporadic payloads (counter or identified format)
 * to transmit buffers, and validates received identified streams.
 */
class INET_API FlexRayDemoApp : public ApplicationBase
{
  protected:
    /**
     * Payload encoding format used by configured application streams.
     */
    enum class PayloadFormat {
        /// Big-endian 16-bit wrapping counter payload.
        COUNTER,
        /// Identified payload prefixed with 32-bit stream ID and 32-bit sequence number.
        IDENTIFIED
    };

    /**
     * Policy applied when validating received frames of an identified stream.
     */
    enum class ReceptionPolicy {
        /// Accept every valid received frame independently across channels and repetitions.
        INDEPENDENT,
        /// Accept only frames whose sequence number strictly exceeds the highest seen for the stream.
        LATEST_VALUE
    };

    /**
     * Configuration and runtime state for a single configured transmit stream.
     */
    struct ConfiguredStream {
        /// Positive stream identifier from the `<stream>` XML element.
        uint32_t id = 0;
        /// Target FlexRay slot ID in `[1, 2047]`.
        int slotId = 0;
        /// Channel specification string (`"A"`, `"B"`, or `"AB"`).
        std::string channels;
        /// Payload size in bytes (even, >= 2 for counter, >= 8 for identified).
        int payloadBytes = 0;
        /// Payload encoding format for generated messages.
        PayloadFormat payloadFormat = PayloadFormat::COUNTER;
        /// FlexRay cycle repetition period for the target transmit buffer.
        int cycleRepetition = 1;
        /// FlexRay cycle offset for the target transmit buffer.
        int cycleOffset = 0;
        /// True for sporadic traffic, false for strictly periodic traffic.
        bool sporadic = false;
        /// Fixed inter-generation period for periodic streams.
        simtime_t period = SIMTIME_ZERO;
        /// Minimum inter-arrival bound for sporadic streams.
        simtime_t minimumInterarrival = SIMTIME_ZERO;
        /// Maximum random additional delay above @ref minimumInterarrival for sporadic streams.
        simtime_t maximumAdditionalDelay = SIMTIME_ZERO;
        /// Initial start offset after entering run mode.
        simtime_t phase = SIMTIME_ZERO;
        /// Wrapping 16-bit counter used when @ref payloadFormat is @ref PayloadFormat::COUNTER.
        uint16_t counter = 0;
        /// Next 32-bit sequence number used when @ref payloadFormat is @ref PayloadFormat::IDENTIFIED.
        uint64_t nextSequence = 0;
        /// Self-message timer scheduling the next stream write.
        cMessage *timer = nullptr;
    };

    /**
     * Configuration entry for an expected incoming identified stream.
     */
    struct ReceptionConfig {
        /// Expected stream identifier.
        uint32_t id = 0;
        /// FlexRay slot ID carrying the stream.
        int slotId = 0;
        /// Channel specification string (`"A"`, `"B"`, or `"AB"`).
        std::string channels;
        /// Expected payload format (must be @ref PayloadFormat::IDENTIFIED).
        PayloadFormat payloadFormat = PayloadFormat::IDENTIFIED;
        /// Expected payload length in bytes.
        int payloadBytes = 0;
        /// Duplicate and ordering policy applied to received messages.
        ReceptionPolicy receptionPolicy = ReceptionPolicy::INDEPENDENT;
    };

    /**
     * Per-(slot, channel) reception lookup record derived from @ref ReceptionConfig.
     */
    struct ReceptionMapping {
        /// Expected stream identifier on this slot and channel.
        uint32_t streamId = 0;
        /// Expected payload length in bytes.
        int payloadBytes = 0;
        /// Reception filtering policy applied to valid frames.
        ReceptionPolicy receptionPolicy = ReceptionPolicy::INDEPENDENT;
    };

    /// Reference to the cluster-wide FlexRay schedule module.
    ModuleRefByPar<FlexRayClusterConfiguration> configuration;
    /// Configured transmit streams parsed from the `traffic` XML parameter.
    std::deque<ConfiguredStream> streams;
    /// Configured reception expectations parsed from the `reception` XML parameter.
    std::vector<ReceptionConfig> receptionConfigs;
    /// Lookup table mapping `(slotId, channel)` to reception validation rules.
    std::map<std::pair<int, int>, ReceptionMapping> receptionMap;
    /// Highest accepted sequence number per stream ID for @ref ReceptionPolicy::LATEST_VALUE.
    std::map<uint32_t, std::optional<uint32_t>> highestSequenceByStream;
    /// Cached number of static slots from the cluster configuration.
    int staticSlots = 0;
    /// Self-message triggering initial channel wakeup progression.
    cMessage *bootTimer = nullptr;
    /// Self-message enforcing the `runAt` start delay before issuing `FLEXRAY_RUN`.
    cMessage *runTimer = nullptr;
    /// Legacy periodic timer for writing static slot buffers when `<traffic>` is empty.
    cMessage *staticWriteTimer = nullptr;
    /// Legacy periodic timer for writing dynamic slot buffers when `<traffic>` is empty.
    cMessage *dynamicWriteTimer = nullptr;
    /// Signal emitted when the application issues `FLEXRAY_RUN`.
    simsignal_t runIssuedSignal;
    /// Signal emitted with the channel index when a remote wakeup is indicated.
    simsignal_t remoteWakeupChannelSignal;
    /// Signal emitted with the channel index when wakeup completes on a channel.
    simsignal_t wakeupCompletedChannelSignal;
    /// Signals (`receivedOnA`, `receivedOnB`) emitted with the slot ID upon payload reception.
    std::array<simsignal_t, 2> receivedSignals;
    /// Signal emitted with a @ref FlexRayApplicationEvent for identified stream events.
    simsignal_t applicationEventSignal = -1;
    /// Channels attached to this node (`"A"`, `"B"`, or `"AB"`).
    std::string attachedChannels;
    /// Subset of attached channels on which this application initiates wakeup.
    std::string wakeupChannels;
    /// Index into @ref wakeupChannels for the currently active wakeup step.
    size_t wakeupIndex = 0;
    /// Bitmask of attached channels whose PHY drivers are currently awake.
    unsigned awakeDrivers = 0;
    /// Bitmask of channels listed in @ref attachedChannels.
    unsigned attachedDrivers = 0;
    /// Wrapping sequence byte used by legacy @ref writeBuffers writes.
    uint8_t sequence = 0;
    /// True once the controller has been placed in `READY` state via `FLEXRAY_CONFIG_COMPLETE`.
    bool configured = false;
    /// True once `FLEXRAY_RUN` has been issued and traffic generation has started.
    bool started = false;

    /**
     * Initializes timers, signals, channel masks, and XML traffic/reception configs.
     * @param stage Current module initialization stage.
     */
    void initialize(int stage) override;

    /**
     * Validates XML configs against the cluster schedule and schedules boot and run timers.
     * @param operation Lifecycle start operation context.
     */
    void handleStartOperation(LifecycleOperation *operation) override;

    /**
     * Cancels all pending application timers on graceful node stop.
     * @param operation Lifecycle stop operation context.
     */
    void handleStopOperation(LifecycleOperation *operation) override;

    /**
     * Cancels all pending application timers on node crash.
     * @param operation Lifecycle crash operation context.
     */
    void handleCrashOperation(LifecycleOperation *operation) override;

    /**
     * Dispatches self-timers, received FlexRay data packets, and controller status indications.
     * @param message Incoming message or self-timer event.
     */
    void handleMessageWhenUp(cMessage *message) override;

    /**
     * Discards messages arriving while the application module is down.
     * @param message Incoming message to delete.
     */
    void handleMessageWhenDown(cMessage *message) override;

    /// Cancels all lifecycle, legacy write, and per-stream timers.
    void clearTimers();

    /// Parses transmit stream definitions from the `traffic` XML parameter.
    void parseTrafficConfiguration();

    /// Parses expected incoming stream definitions from the `reception` XML parameter.
    void parseReceptionConfiguration();

    /// Validates @ref streams against the cluster cycle and node transmit buffer table.
    void validateTrafficConfiguration();

    /// Validates @ref receptionConfigs and populates @ref receptionMap.
    void validateReceptionConfiguration();

    /**
     * Validates a received FlexRay payload and applies the stream reception policy.
     * @param packet Received payload packet from the FlexRay controller.
     * @param indication FlexRay reception indication tag containing slot, cycle, and channel.
     */
    void handleReceivedPayload(Packet& packet, const FlexRayInd& indication);

    /**
     * Emits an @ref FlexRayApplicationEvent::Kind::ACCEPTED event for a valid identified message.
     * @param streamId Accepted stream identifier.
     * @param sequence Accepted sequence number.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     * @param usefulBytes Useful payload size in bytes excluding the 8-byte identity header.
     */
    virtual void onIdentifiedAccepted(uint32_t streamId, uint32_t sequence, int channel, int usefulBytes);

    /**
     * Emits a @ref FlexRayApplicationEvent::Kind::REJECTED event for an invalid identified message.
     * @param reason Short diagnostic string identifying the rejection cause.
     * @param streamId Decoded stream identifier if available.
     * @param sequence Decoded sequence number if available.
     * @param channel Zero-based channel index (`0` for A, `1` for B).
     */
    virtual void onIdentifiedRejected(const char *reason, std::optional<uint32_t> streamId,
            std::optional<uint32_t> sequence, int channel);

    /**
     * Generates and writes the next payload for a configured transmit stream.
     * @param stream Transmit stream configuration and state to advance.
     */
    void writeStream(ConfiguredStream& stream);

    /// Initiates wakeup on the next channel in @ref wakeupChannels or calls @ref maybeRun.
    void wakeNextChannel();

    /// Starts controller communication and traffic timers when wakeup, drivers, and `runAt` are satisfied.
    void maybeRun();

    /**
     * Processes wakeup and remote-wakeup status indications from the controller.
     * @param status Controller status indication tag.
     */
    void handleStatus(const FlexRayStatusInd& status);

    /**
     * Sends a host control command to the FlexRay controller.
     * @param command Host command code to execute.
     * @param channel Zero-based channel index for channel-scoped commands.
     */
    void issueCommand(FlexRayHostCommand command, int channel = 0);

    /**
     * Writes a 2-byte node-index and sequence payload to legacy transmit buffers.
     * @param channels Channel string (`"A"`, `"B"`, or `"AB"`).
     * @param slotId Target FlexRay slot ID.
     * @param repetition Cycle repetition period for the target buffer.
     */
    void writeBuffers(const char *channels, int slotId, int repetition);

  public:
    /// Cancels and deletes all allocated application timers.
    ~FlexRayDemoApp();
};

} // namespace inet::flexray

#endif
