// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_UNDERWATERFORWARDER_H
#define __INET_UNDERWATERFORWARDER_H

#include <array>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Delivers a locally accepted underwater record with its origin, sequence, lifetime and payload
 * intact.
 */
class INET_API UnderwaterObservationIndication : public cMessage
{
  public:
    uint32_t originId;
    uint64_t sequence;
    simtime_t created;
    simtime_t expiry;
    std::vector<uint8_t> payload;

    UnderwaterObservationIndication(uint32_t origin, uint64_t sequence, simtime_t created, simtime_t expiry,
                                    const std::vector<uint8_t>& payload) :
        cMessage("underwater observation indication"), originId(origin), sequence(sequence),
        created(created), expiry(expiry), payload(payload) {}
    UnderwaterObservationIndication *dup() const override { return new UnderwaterObservationIndication(*this); }
};

/**
 * @ingroup maritime_underwater
 *
 * Relays observations by one-hop acoustic UDP broadcast. The routing policy uses depth or geometry
 * to schedule forwarding and suppress redundant copies.
 */
class INET_API UnderwaterForwarder : public ApplicationBase, public UdpSocket::ICallback
{
  private:
    using Identity = std::pair<uint32_t, uint64_t>;
    enum Algorithm : uint8_t { FLOODING, DBR, VBF, HH_VBF };

    struct Record {
        Identity id;
        uint16_t remainingHops;
        uint32_t previousDepthMm;
        simtime_t created;
        simtime_t expiry;
        std::vector<uint8_t> payload;
        std::array<int64_t, 3> source = {};
        std::array<int64_t, 3> target = {};
        std::array<int64_t, 3> forwarder = {};
    };

    struct Pending {
        Record record;
        simtime_t due;
        long double minimumSuitability = 0;
        std::set<Ipv4Address> forwarders;
        bool vbfHistoryFull = false;
        uint32_t localDepthMm = 0;
        std::array<int64_t, 3> localPositionMm = {};
        std::optional<simtime_t> estimateExpiry;
        std::optional<simtime_t> estimateDelivered;
    };

    struct DepthEstimate {
        uint32_t depthMm;
        simtime_t expiry;
    };

    struct PositionEstimate {
        std::array<int64_t, 3> positionMm;
        simtime_t expiry;
    };

    struct DepthUpdate {
        simtime_t time;
        std::optional<DepthEstimate> estimate;
    };

    static constexpr int HEADER_BYTES = 30;
    static constexpr int VBF_HEADER_BYTES = 62;
    static constexpr int IPV4_UDP_BYTES = 28;
    static constexpr int IPV4_MIN_MTU = 68;
    static constexpr int UDP_MAX_BYTES = 65507;

    UdpSocket socket;
    cMessage *timer = nullptr;
    NetworkInterface *acousticInterface = nullptr;
    int port = -1;
    bool accepting = false;
    bool relay = false;
    bool sink = false;
    Algorithm algorithm = FLOODING;
    int64_t dbrRangeMm = 0;
    int64_t dbrDeltaMm = 0;
    long double dbrSoundSpeed = 0;
    std::array<int64_t, 3> vbfPosition = {};
    std::array<int64_t, 3> vbfTarget = {};
    int64_t vbfPipeRadiusMm = 0;
    int64_t vbfRangeMm = 0;
    int64_t hhVbfRedundancyRadiusMm = 0;
    long double vbfSoundSpeed = 0;
    long double vbfDelayFactor = 0;
    long double vbfThreshold = 0;
    uint32_t originId = 0;
    uint32_t depthMm = 0;
    bool useLiveDepth = false;
    int depthAdapterId = -1;
    std::vector<DepthUpdate> depthUpdates;
    size_t nextDepthUpdate = 0;
    std::optional<DepthEstimate> activeDepthEstimate;
    bool useLivePosition = false;
    int positionAdapterId = -1;
    std::optional<PositionEstimate> activePositionEstimate;
    simtime_t estimateDelivered;
    double estimateInitialError = 0;
    double estimateErrorGrowth = 0;
    double estimateErrorLimit = -1;
    size_t noFixCapacity = 0;
    std::map<Identity, std::pair<simtime_t, std::unique_ptr<Packet>>> noFixPackets;
    int64_t noFixFull = 0;
    uint16_t initialHopBudget = 0;
    uint64_t nextSequence = 0;
    int64_t remaining = 0;
    simtime_t startTime;
    simtime_t sendInterval;
    simtime_t maxAge;
    std::optional<simtime_t> sourceDue;
    std::vector<uint8_t> sourcePayload;
    cRNG *rng = nullptr;
    uint32_t jitterNs = 0;
    size_t maxPayloadBytes = 0;
    size_t pendingCapacity = 0;
    size_t historyCapacity = 0;
    size_t sinkCapacity = 0;
    std::map<Identity, Pending> pending;
    std::deque<std::pair<Identity, simtime_t>> forwarded;
    std::map<Identity, Record> delivered;
    int64_t sourceSubmitted = 0;
    int64_t relaySubmitted = 0;
    int64_t sinkUnique = 0;
    int64_t malformed = 0;
    int64_t wrongIngress = 0;
    int64_t duplicate = 0;
    int64_t conflict = 0;
    int64_t ownOrigin = 0;
    int64_t pendingFull = 0;
    int64_t sinkFull = 0;
    int64_t historyEvictions = 0;
    int64_t expired = 0;
    int64_t zeroBudget = 0;
    int64_t jitterDraws = 0;
    int64_t stoppedDiscards = 0;
    int64_t outOfRange = 0;
    int64_t cancelled = 0;
    int64_t advanced = 0;
    int64_t estimateUnavailable = 0;
    int64_t estimateDiscards = 0;

    static uint64_t readUnsigned(const std::vector<uint8_t>& bytes, size_t offset, size_t length);
    static void appendUnsigned(std::vector<uint8_t>& bytes, uint64_t value, size_t length);
    static bool sameContent(const Record& first, const Record& second);
    static long double roundToEven(long double value);
    bool usesCoordinates() const { return algorithm == VBF || algorithm == HH_VBF; }
    int headerBytes() const { return usesCoordinates() ? VBF_HEADER_BYTES : HEADER_BYTES; }
    std::optional<Record> decode(const Packet& packet);
    simtime_t computeDbrHold(int64_t progressMm) const;
    simtime_t computeVbfHold(long double suitability, long double distanceMm) const;
    void rememberForwardingDecision(const Record& record);
    void submit(const Record& record, uint16_t budget, uint32_t localDepthMm, const std::array<int64_t, 3>& localPositionMm);
    void loadDepthTrace();
    void applyDepthUpdates(simtime_t now);
    void expire();
    void scheduleNext();
    void clearState();
    bool withinErrorLimit(simtime_t deliveredAt) const;
    bool liveEstimateUsable() const;
    void resumeNoFixPackets();

  protected:
    virtual std::vector<uint8_t> buildSourcePayload(uint32_t origin, uint64_t sequence, simtime_t created,
                                                    const std::vector<uint8_t>& payload) const { return payload; }
    void initialize(int stage) override;
    void handleMessageWhenUp(cMessage *message) override;
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    void socketErrorArrived(UdpSocket *, Indication *indication) override { delete indication; }
    void socketClosed(UdpSocket *) override;
    void finish() override;

  public:
    /**
     * Supply a depth in millimetres from the configured adapter. While active, the relay
     * requires a future exclusive expiry.
     */
    void updateLiveDepth(uint32_t depthMm, simtime_t exclusiveExpiry);
    /** Invalidate the current depth estimate and discard pending forwards that relied on it. */
    void withdrawLiveDepth();
    /**
     * Supply a 3D position in millimetres from the configured adapter. While active, the relay
     * requires coordinates within the VBF domain and a future exclusive expiry.
     */
    void updateLivePosition(const std::array<int64_t, 3>& positionMm, simtime_t exclusiveExpiry);
    /** Invalidate the current 3D position estimate and discard pending forwards that relied on it. */
    void withdrawLivePosition();
    ~UnderwaterForwarder() override { if (timer != nullptr) cancelAndDelete(timer); }
};

} // namespace inet

#endif
