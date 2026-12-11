// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <tuple>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

class UnderwaterForwarder : public ApplicationBase, public UdpSocket::ICallback
{
  private:
    using Identity = std::pair<uint32_t, uint64_t>;
    enum Algorithm : uint8_t { FLOODING, DBR };

    struct Record {
        Identity id;
        uint16_t remainingHops;
        uint32_t previousDepthMm;
        simtime_t created;
        simtime_t expiry;
        std::vector<uint8_t> payload;
    };

    struct Pending {
        Record record;
        simtime_t due;
    };

    static constexpr int HEADER_BYTES = 30;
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
    uint32_t originId = 0;
    uint32_t depthMm = 0;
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

    static uint64_t readUnsigned(const std::vector<uint8_t>& bytes, size_t offset, size_t length);
    static void appendUnsigned(std::vector<uint8_t>& bytes, uint64_t value, size_t length);
    static bool sameContent(const Record& first, const Record& second);
    static long double roundToEven(long double value);
    std::optional<Record> decode(const Packet& packet);
    simtime_t computeDbrHold(int64_t progressMm) const;
    void submit(const Record& record, uint16_t budget);
    void expire();
    void scheduleNext();
    void clearState();

  protected:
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
    ~UnderwaterForwarder() override { if (timer != nullptr) cancelAndDelete(timer); }
};

Define_Module(UnderwaterForwarder);

void UnderwaterForwarder::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage != INITSTAGE_LOCAL)
        return;
    auto configuredOrigin = par("originId").intValue();
    auto depth = static_cast<long double>(par("depth").doubleValue());
    long double configuredDepth = roundToEven(depth * 1000);
    const auto mode = par("algorithm").stdstringValue();
    if (mode == "dbr") {
        algorithm = DBR;
        dbrRangeMm = par("dbrRangeMm").intValue();
        dbrDeltaMm = par("dbrDeltaMm").intValue();
        dbrSoundSpeed = par("dbrSoundSpeed").doubleValue();
        if (dbrRangeMm <= 0 || dbrRangeMm > std::numeric_limits<uint32_t>::max() ||
            dbrDeltaMm <= 0 || dbrDeltaMm > dbrRangeMm || !std::isfinite(dbrSoundSpeed) || dbrSoundSpeed <= 0)
            throw cRuntimeError("Invalid DBR holding-time parameters");
        computeDbrHold(0);
    }
    else if (mode != "flooding")
        throw cRuntimeError("Unknown underwater forwarding algorithm");
    auto configuredBudget = par("initialHopBudget").intValue();
    auto configuredPort = par("port").intValue();
    auto configuredMaxPayload = par("maxPayloadBytes").intValue();
    auto configuredJitter = par("jitterNs").intValue();
    auto rngIndex = par("jitterRng").intValue();
    if (rngIndex < 0 || rngIndex > std::numeric_limits<int>::max())
        throw cRuntimeError("Invalid flooding RNG index");
    rng = getRNG(rngIndex);
    remaining = par("recordCount").intValue();
    startTime = par("startTime");
    sendInterval = par("sendInterval");
    maxAge = par("maxAge");
    if (SimTime::getScaleExp() != -9 || configuredOrigin <= 0 ||
        configuredOrigin > std::numeric_limits<uint32_t>::max() || !std::isfinite(depth) || depth < 0 ||
        configuredDepth > std::numeric_limits<uint32_t>::max() || configuredBudget < 0 ||
        configuredBudget > std::numeric_limits<uint16_t>::max() || configuredPort <= 0 ||
        configuredPort > std::numeric_limits<uint16_t>::max() || configuredMaxPayload < 0 ||
        configuredMaxPayload > UDP_MAX_BYTES - HEADER_BYTES || configuredJitter < 0 ||
        (configuredJitter > 0 && static_cast<uint64_t>(configuredJitter) + 1 >= rng->intRandMax()) ||
        (algorithm == DBR && configuredJitter != 0) || remaining < 0 ||
        startTime < SIMTIME_ZERO || sendInterval <= SIMTIME_ZERO || maxAge <= SIMTIME_ZERO ||
        par("pendingCapacity").intValue() <= 0 || par("historyCapacity").intValue() <= 0 ||
        par("sinkCapacity").intValue() <= 0 || par("stopOperationTimeout").doubleValue() <= 0)
        throw cRuntimeError("Invalid underwater forwarding configuration");
    originId = configuredOrigin;
    depthMm = configuredDepth;
    initialHopBudget = configuredBudget;
    port = configuredPort;
    maxPayloadBytes = configuredMaxPayload;
    jitterNs = configuredJitter;
    pendingCapacity = par("pendingCapacity").intValue();
    historyCapacity = par("historyCapacity").intValue();
    sinkCapacity = par("sinkCapacity").intValue();
    relay = par("relay");
    sink = par("sink");
    auto payload = par("payload").stdstringValue();
    sourcePayload.assign(payload.begin(), payload.end());
    timer = new cMessage("underwater forwarding");
    timer->setSchedulingPriority(1);
}

void UnderwaterForwarder::handleStartOperation(LifecycleOperation *)
{
    auto interfaceTable = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
    acousticInterface = interfaceTable->findInterfaceByName(par("acousticInterface").stringValue());
    if (acousticInterface == nullptr || acousticInterface->getMtu() < IPV4_MIN_MTU)
        throw cRuntimeError("Underwater forwarding requires an IPv4 interface with at least 68 B MTU");
    if (remaining > 0 && sourcePayload.size() > std::min(maxPayloadBytes,
            static_cast<size_t>(acousticInterface->getMtu() - IPV4_UDP_BYTES - HEADER_BYTES)))
        throw cRuntimeError("Underwater forwarding source payload exceeds the configured IPv4 budget");
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(port);
    socket.setBroadcast(true);
    socket.setTimeToLive(1);
    accepting = true;
    if (remaining > 0)
        sourceDue = std::max(startTime, simTime());
    scheduleNext();
}

void UnderwaterForwarder::clearState()
{
    accepting = false;
    cancelEvent(timer);
    sourceDue.reset();
    stoppedDiscards += pending.size();
    pending.clear();
    forwarded.clear();
    delivered.clear();
}

void UnderwaterForwarder::handleStopOperation(LifecycleOperation *)
{
    clearState();
    socket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void UnderwaterForwarder::handleCrashOperation(LifecycleOperation *operation)
{
    clearState();
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void UnderwaterForwarder::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

uint64_t UnderwaterForwarder::readUnsigned(const std::vector<uint8_t>& bytes, size_t offset, size_t length)
{
    uint64_t value = 0;
    for (size_t i = 0; i < length; i++)
        value = (value << 8) | bytes[offset + i];
    return value;
}

void UnderwaterForwarder::appendUnsigned(std::vector<uint8_t>& bytes, uint64_t value, size_t length)
{
    for (size_t i = length; i > 0; i--)
        bytes.push_back(static_cast<uint8_t>(value >> (8 * (i - 1))));
}

bool UnderwaterForwarder::sameContent(const Record& first, const Record& second)
{
    return first.created == second.created && first.payload == second.payload;
}

long double UnderwaterForwarder::roundToEven(long double value)
{
    long double base = std::floor(value);
    long double fraction = value - base;
    return base + (fraction > 0.5L || (fraction == 0.5L && std::fmod(base, 2) != 0));
}

simtime_t UnderwaterForwarder::computeDbrHold(int64_t progressMm) const
{
    // R, d and delta are in mm and sound speed is in m/s.
    long double ns = 2000000.L * dbrRangeMm * (dbrRangeMm - progressMm) / (dbrSoundSpeed * dbrDeltaMm);
    auto ticks = roundToEven(ns);
    if (!std::isfinite(ticks) || ticks >= 0x1p63L)
        throw cRuntimeError("DBR holding time exceeds the simulation time range");
    return SimTime::fromRaw(static_cast<int64_t>(ticks));
}

std::optional<UnderwaterForwarder::Record> UnderwaterForwarder::decode(const Packet& packet)
{
    auto bits = packet.getDataLength().get<b>();
    auto ipv4Budget = acousticInterface->getMtu() - IPV4_UDP_BYTES - HEADER_BYTES;
    if (packet.hasBitError() || bits < HEADER_BYTES * 8 || bits % 8 != 0 || ipv4Budget < 0 ||
        static_cast<uint64_t>(bits / 8 - HEADER_BYTES) > std::min(maxPayloadBytes, static_cast<size_t>(ipv4Budget)))
        return std::nullopt;
    Ptr<const BytesChunk> chunk;
    try {
        chunk = packet.peekDataAsBytes();
    }
    catch (const cRuntimeError&) {
        return std::nullopt;
    }
    const auto& bytes = chunk->getBytes();
    auto origin = readUnsigned(bytes, 4, 4);
    auto created = readUnsigned(bytes, 16, 8);
    if (bytes[0] != 1 || bytes[1] != algorithm || origin == 0 || created > static_cast<uint64_t>(simTime().raw()) ||
        readUnsigned(bytes, 28, 2) != bytes.size() - HEADER_BYTES)
        return std::nullopt;
    auto creation = SimTime::fromRaw(created);
    if (maxAge > SimTime::getMaxTime() - creation)
        return std::nullopt;
    return Record{{static_cast<uint32_t>(origin), readUnsigned(bytes, 8, 8)},
        static_cast<uint16_t>(readUnsigned(bytes, 2, 2)), static_cast<uint32_t>(readUnsigned(bytes, 24, 4)),
        creation, creation + maxAge, {bytes.begin() + HEADER_BYTES, bytes.end()}};
}

void UnderwaterForwarder::submit(const Record& record, uint16_t budget)
{
    std::vector<uint8_t> bytes;
    bytes.reserve(HEADER_BYTES + record.payload.size());
    bytes.push_back(1);
    bytes.push_back(algorithm);
    appendUnsigned(bytes, budget, 2);
    appendUnsigned(bytes, record.id.first, 4);
    appendUnsigned(bytes, record.id.second, 8);
    appendUnsigned(bytes, record.created.raw(), 8);
    appendUnsigned(bytes, depthMm, 4);
    appendUnsigned(bytes, record.payload.size(), 2);
    bytes.insert(bytes.end(), record.payload.begin(), record.payload.end());
    auto packet = std::make_unique<Packet>("underwater observation", makeShared<BytesChunk>(std::move(bytes)));
    packet->addTag<InterfaceReq>()->setInterfaceId(acousticInterface->getInterfaceId());
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    if (forwarded.size() == historyCapacity) {
        forwarded.pop_front();
        historyEvictions++;
    }
    forwarded.emplace_back(record.id, record.expiry);
    emit(packetSentSignal, packet.get());
    socket.sendTo(packet.release(), Ipv4Address::ALLONES_ADDRESS, port);
}

void UnderwaterForwarder::expire()
{
    auto now = simTime();
    for (auto it = pending.begin(); it != pending.end();) {
        if (it->second.record.expiry <= now) {
            it = pending.erase(it);
            expired++;
        }
        else
            ++it;
    }
    for (auto it = delivered.begin(); it != delivered.end();) {
        if (it->second.expiry <= now)
            it = delivered.erase(it);
        else
            ++it;
    }
    forwarded.erase(std::remove_if(forwarded.begin(), forwarded.end(),
        [now](const auto& entry) { return entry.second <= now; }), forwarded.end());
}

void UnderwaterForwarder::scheduleNext()
{
    auto due = sourceDue;
    for (const auto& entry : pending) {
        auto candidate = std::min(entry.second.due, entry.second.record.expiry);
        if (!due || candidate < *due)
            due = candidate;
    }
    if (due) {
        if (!timer->isScheduled() || timer->getArrivalTime() != *due)
            rescheduleAt(*due, timer);
    }
    else
        cancelEvent(timer);
}

void UnderwaterForwarder::handleMessageWhenUp(cMessage *message)
{
    if (message != timer) {
        socket.processMessage(message);
        return;
    }
    expire();
    auto now = simTime();
    if (sourceDue == now) {
        if (nextSequence == std::numeric_limits<uint64_t>::max() || maxAge > SimTime::getMaxTime() - now)
            throw cRuntimeError("Underwater forwarding source identity or deadline overflow");
        Record record{{originId, nextSequence++}, initialHopBudget, depthMm, now, now + maxAge, sourcePayload};
        submit(record, initialHopBudget);
        sourceSubmitted++;
        remaining--;
        sourceDue = remaining > 0 && sendInterval <= SimTime::getMaxTime() - now ?
            std::optional(now + sendInterval) : std::nullopt;
    }
    while (true) {
        auto next = std::min_element(pending.begin(), pending.end(), [](const auto& a, const auto& b) {
            return std::tie(a.second.due, a.first) < std::tie(b.second.due, b.first);
        });
        if (next == pending.end() || next->second.due > now)
            break;
        auto record = std::move(next->second.record);
        pending.erase(next);
        submit(record, record.remainingHops - 1);
        relaySubmitted++;
    }
    scheduleNext();
}

void UnderwaterForwarder::socketDataArrived(UdpSocket *, Packet *packet)
{
    std::unique_ptr<Packet> owned(packet);
    if (!accepting)
        return;
    const auto& input = packet->findTag<InterfaceInd>();
    const auto& addresses = packet->findTag<L3AddressInd>();
    if (!input || input->getInterfaceId() != acousticInterface->getInterfaceId() || !addresses ||
        addresses->getDestAddress() != Ipv4Address::ALLONES_ADDRESS) {
        wrongIngress++;
        return;
    }
    auto record = decode(*packet);
    if (!record) {
        malformed++;
        return;
    }
    expire();
    scheduleNext();
    if (record->expiry <= simTime()) {
        expired++;
        return;
    }
    if (record->id.first == originId) {
        ownOrigin++;
        return;
    }
    int64_t progressMm = static_cast<int64_t>(record->previousDepthMm) - depthMm;
    if (algorithm == DBR && std::abs(progressMm) > dbrRangeMm) {
        outOfRange++;
        return;
    }
    auto pendingEntry = pending.find(record->id);
    auto deliveredEntry = delivered.find(record->id);
    if ((pendingEntry != pending.end() && !sameContent(pendingEntry->second.record, *record)) ||
        (deliveredEntry != delivered.end() && !sameContent(deliveredEntry->second, *record))) {
        conflict++;
        return;
    }
    bool seenDelivery = deliveredEntry != delivered.end();
    if (sink && !seenDelivery) {
        if (delivered.size() == sinkCapacity) {
            sinkFull++;
            return;
        }
        delivered.emplace(record->id, *record);
        sinkUnique++;
        emit(packetReceivedSignal, packet);
    }
    if (algorithm == DBR && progressMm <= 0) {
        if (pendingEntry != pending.end()) {
            pending.erase(pendingEntry);
            cancelled++;
            scheduleNext();
        }
        return;
    }
    if (std::any_of(forwarded.begin(), forwarded.end(), [&](const auto& entry) { return entry.first == record->id; }) ||
        (algorithm == FLOODING && pendingEntry != pending.end()) || (!relay && seenDelivery)) {
        duplicate++;
        return;
    }
    if (!relay)
        return;
    if (record->remainingHops == 0) {
        zeroBudget++;
        return;
    }
    if (pendingEntry == pending.end() && pending.size() == pendingCapacity) {
        pendingFull++;
        return;
    }
    auto now = simTime();
    auto delay = SIMTIME_ZERO;
    if (algorithm == DBR)
        delay = computeDbrHold(progressMm);
    else if (jitterNs != 0) {
        if (jitterNs > static_cast<uint64_t>(SimTime::getMaxTime().raw() - now.raw()))
            throw cRuntimeError("Flooding jitter exceeds remaining simulation time");
        delay = SimTime::fromRaw(rng->intRand(jitterNs + 1));
        jitterDraws++;
    }
    if (delay > SimTime::getMaxTime() - now)
        throw cRuntimeError("DBR holding time exceeds remaining simulation time");
    auto due = now + delay;
    if (pendingEntry != pending.end()) {
        if (due < pendingEntry->second.due) {
            pendingEntry->second.due = due;
            advanced++;
            scheduleNext();
        }
        return;
    }
    auto id = record->id;
    pending.emplace(id, Pending{std::move(*record), due});
    scheduleNext();
}

void UnderwaterForwarder::finish()
{
    ApplicationBase::finish();
    recordScalar("sourceSubmitted", sourceSubmitted);
    recordScalar("relaySubmitted", relaySubmitted);
    recordScalar("sinkUnique", sinkUnique);
    recordScalar("malformed", malformed);
    recordScalar("wrongIngress", wrongIngress);
    recordScalar("duplicate", duplicate);
    recordScalar("conflict", conflict);
    recordScalar("ownOrigin", ownOrigin);
    recordScalar("pendingFull", pendingFull);
    recordScalar("sinkFull", sinkFull);
    recordScalar("historyEvictions", historyEvictions);
    recordScalar("expired", expired);
    recordScalar("zeroBudget", zeroBudget);
    recordScalar("jitterDraws", jitterDraws);
    recordScalar("stoppedDiscards", stoppedDiscards);
    recordScalar("outOfRange", outOfRange);
    recordScalar("cancelled", cancelled);
    recordScalar("advanced", advanced);
    recordScalar("pending", pending.size());
}

} // namespace inet
