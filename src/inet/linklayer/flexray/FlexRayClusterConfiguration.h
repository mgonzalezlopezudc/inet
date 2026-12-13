//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYCLUSTERCONFIGURATION_H
#define __INET_FLEXRAYCLUSTERCONFIGURATION_H

#include <array>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/flexray/FlexRayFrameSerializer.h"

namespace inet::flexray {

/**
 * Composite key uniquely identifying a FlexRay transmit buffer on a node.
 */
struct FlexRayBufferKey
{
    /// Assigned FlexRay static or dynamic slot identifier.
    int slotId;
    /// Target FlexRay bus channel (`A` or `B`).
    FlexRayChannel channel;
    /// Cycle repetition period in communication cycles.
    int cycleRepetition;
    /// Cycle offset within `[0, cycleRepetition - 1]`.
    int cycleOffset;

    /**
     * Strict weak ordering comparison for associative container lookup.
     * @param other Another buffer key to compare against.
     * @return True if this key precedes @p other lexicographically.
     */
    bool operator<(const FlexRayBufferKey& other) const
    {
        return std::tie(slotId, channel, cycleRepetition, cycleOffset) <
            std::tie(other.slotId, other.channel, other.cycleRepetition, other.cycleOffset);
    }

    /**
     * Tests whether this buffer is scheduled to transmit in @p cycle.
     * @param cycle Current FlexRay cycle counter.
     * @return True if `cycle % cycleRepetition == cycleOffset`.
     */
    bool matchesCycle(int cycle) const { return cycle % cycleRepetition == cycleOffset; }
};

/**
 * Configuration of a single transmit buffer owned by a FlexRay node.
 */
struct FlexRayTransmitConfiguration
{
    /// Slot, channel, and cycle-multiplexing key for this transmit buffer.
    FlexRayBufferKey key;
    /// Precomputed 11-bit FlexRay header CRC for frames sent from this buffer.
    uint16_t headerCrc;
    /// Payload length in 16-bit words (`0..127`).
    int payloadWords;
    /// True for single-shot transmission mode; false for continuous mode.
    bool singleShot;
};

/**
 * Per-node FlexRay controller, timing, wakeup, and transmit buffer parameters.
 */
struct FlexRayNodeConfiguration
{
    /// Attached channel enable flags (`[channel A, channel B]`).
    std::array<bool, 2> channels;
    /// Key slot ID used for startup and sync frame transmission (`pKeySlotID`, `0` if none).
    int keySlotId;
    /// Number of bit times after transmission during which reception is ignored (`gdIgnoreAfterTx`).
    int ignoreAfterTx;
    /// Last minislot index in which dynamic transmission may begin (`pLatestTx`).
    int latestTx;
    /// Per-channel propagation delay compensation in microticks (`pDelayCompensationA/B`).
    std::array<int, 2> delayCompensation;
    /// Frame decoding correction in microticks (`pDecodingCorrection`).
    int decodingCorrection;
    /// Maximum accepted startup frame deviation in microticks (`pdAcceptedStartupRange`).
    int acceptedStartupRange;
    /// Cluster drift damping threshold in microticks (`pClusterDriftDamping`).
    int driftDamping;
    /// Macrotick within the NIT where offset correction starts (`pOffsetCorrectionStart`).
    int offsetCorrectionStart;
    /// Maximum magnitude of offset correction in microticks (`pOffsetCorrectionOut`).
    int offsetCorrectionOut;
    /// Maximum magnitude of rate correction in microticks (`pRateCorrectionOut`).
    int rateCorrectionOut;
    /// Whether clock correction loss forces a transition to `HALT` (`pAllowHaltDueToClock`).
    bool allowHaltDueToClock;
    /// Consecutive double cycles with valid correction required to recover from `NORMAL_PASSIVE` (`pAllowPassiveToActive`).
    int allowPassiveToActive;
    /// Listen timeout in microticks (`pdListenTimeout`).
    int listenTimeout;
    /// Number of wakeup symbols transmitted in a wakeup pattern (`pWakeupPattern`).
    int wakeupPattern;
    /// Per-channel macrotick initial offset (`pMacroInitialOffsetA/B`).
    std::array<int, 2> macroInitialOffset;
    /// Per-channel microtick initial offset (`pMicroInitialOffsetA/B`).
    std::array<int, 2> microInitialOffset;
    /// List of transmit buffers assigned to this node.
    std::vector<FlexRayTransmitConfiguration> transmit;
};

/**
 * Cluster-wide FlexRay communication cycle timing, wakeup, and synchronization parameters.
 */
struct FlexRayCycleConfiguration
{
    /// Number of static slots per cycle (`gNumberOfStaticSlots`).
    int staticSlots;
    /// Duration of one static slot in macroticks (`gdStaticSlot`).
    int staticSlot;
    /// Action point offset within a static slot in macroticks (`gdActionPointOffset`).
    int actionPoint;
    /// Static frame payload length in 16-bit words (`gPayloadLengthStatic`).
    int staticPayloadWords;
    /// Number of minislots in the dynamic segment (`gNumberOfMinislots`).
    int minislots;
    /// Duration of one minislot in macroticks (`gdMinislot`).
    int minislot;
    /// Action point offset within a minislot in macroticks (`gdMinislotActionPointOffset`).
    int minislotActionPoint;
    /// Dynamic slot idle phase in minislots (`gdDynamicSlotIdlePhase`).
    int dynamicIdlePhase;
    /// Symbol window duration in macroticks (`gdSymbolWindow`).
    int symbolWindow;
    /// Network idle time (NIT) duration in macroticks (`gdNIT`).
    int networkIdleTime;
    /// Total macroticks per communication cycle (`gMacroPerCycle`).
    int macroPerCycle;
    /// Maximum cycle counter value (`gCycleCountMax`, odd).
    int cycleCountMax;
    /// Transmission start sequence length in bits (`gdTSSTransmitter`).
    int tssBits;
    /// Maximum distinct sync frame IDs per double cycle (`gSyncFrameIDCountMax`).
    int syncFrameIdCountMax;
    /// Double cycles without valid clock correction before entering `NORMAL_PASSIVE` (`gMaxWithoutClockCorrectionPassive`).
    int maxWithoutClockCorrectionPassive;
    /// Double cycles without valid clock correction before fatal error/halt (`gMaxWithoutClockCorrectionFatal`).
    int maxWithoutClockCorrectionFatal;
    /// Multiplier for listen timeout in noisy wakeup/coldstart conditions (`gListenNoise`).
    int listenNoise;
    /// Active low duration of a transmitted wakeup symbol in bit times (`gdWakeupTxActive`).
    int wakeupTxActive;
    /// Idle duration of a transmitted wakeup symbol in bit times (`gdWakeupTxIdle`).
    int wakeupTxIdle;
    /// Minimum low phase duration for wakeup symbol detection in bit times (`gdWakeupRxLow`).
    int wakeupRxLow;
    /// Minimum idle phase duration for wakeup symbol detection in bit times (`gdWakeupRxIdle`).
    int wakeupRxIdle;
    /// Maximum window enclosing two wakeup symbols in bit times (`gdWakeupRxWindow`).
    int wakeupRxWindow;
    /// Maximum coldstart attempts permitted (`gColdstartAttempts`).
    int coldstartAttempts;
    /// Maximum low phase duration recognized as a collision avoidance symbol in bit times (`gdCASRxLowMax`).
    int casRxLowMax;
    /// Maximum allowed oscillator clock frequency deviation (`gClockDeviationMax`).
    double clockDeviationMax;

    /**
     * Returns the macrotick at which the static segment ends.
     * @return End macrotick of the static segment.
     */
    int getStaticEnd() const { return staticSlots * staticSlot; }

    /**
     * Returns the macrotick at which the dynamic segment starts.
     * @return Start macrotick of the dynamic segment.
     */
    int getDynamicStart() const { return getStaticEnd() + (minislots ? std::max(0, actionPoint - minislotActionPoint) : 0); }

    /**
     * Returns the macrotick at which the symbol window starts.
     * @return Start macrotick of the symbol window.
     */
    int getSymbolWindowStart() const { return getDynamicStart() + minislots * minislot; }

    /**
     * Returns the macrotick at which the network idle time (NIT) starts.
     * @return Start macrotick of the NIT.
     */
    int getNetworkIdleStart() const { return getSymbolWindowStart() + symbolWindow; }
};

/**
 * Module that parses, validates, and serves the XML FlexRay cluster schedule.
 */
class INET_API FlexRayClusterConfiguration : public SimpleModule
{
  protected:
    /// Parsed cluster-wide cycle and physical timing parameters.
    FlexRayCycleConfiguration cycle;
    /// Per-node configuration records keyed by node name.
    std::map<std::string, FlexRayNodeConfiguration> nodes;

    /**
     * Reads and validates the `schedule` XML parameter during `INITSTAGE_LOCAL`.
     * @param stage Current module initialization stage.
     */
    void initialize(int stage) override;

    /**
     * Parses cluster, node, and transmit attributes from the `<cluster>` XML tree.
     * @param cluster Root `<cluster>` XML element.
     */
    void readSchedule(const cXMLElement& cluster);

    /// Validates cycle segment extents, frame duration bounds, key-slot uniqueness, and transmit exclusivity.
    void validateSchedule() const;

  public:
    /**
     * Returns the cluster-wide cycle configuration.
     * @return Const reference to @ref FlexRayCycleConfiguration.
     */
    const FlexRayCycleConfiguration& getCycle() const { return cycle; }

    /**
     * Looks up the configuration for a named node.
     * @param name Node name matching a `<node name="...">` entry in the schedule.
     * @return Const reference to the node's @ref FlexRayNodeConfiguration.
     */
    const FlexRayNodeConfiguration& getNode(const char *name) const;
};

} // namespace inet::flexray

#endif
