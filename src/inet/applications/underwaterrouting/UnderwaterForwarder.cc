// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <deque>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string_view>
#include <tuple>

#include "inet/applications/underwaterrouting/UnderwaterForwarder.h"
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

namespace {

using Position = std::array<int64_t, 3>;
constexpr int64_t MAX_VBF_COORDINATE_MM = 100000000;

Position difference(const Position& a, const Position& b)
{
    return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}

int64_t dot(const Position& a, const Position& b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

__int128_t crossNormSquared(const Position& a, const Position& b)
{
    const auto x = static_cast<__int128_t>(a[1] * b[2] - a[2] * b[1]);
    const auto y = static_cast<__int128_t>(a[2] * b[0] - a[0] * b[2]);
    const auto z = static_cast<__int128_t>(a[0] * b[1] - a[1] * b[0]);
    return x * x + y * y + z * z;
}

bool inVbfPipe(const Position& offset, const Position& axis, int64_t radius)
{
    auto axisSquared = dot(axis, axis);
    auto projection = dot(offset, axis);
    return projection >= 0 && projection <= axisSquared &&
           crossNormSquared(offset, axis) <= static_cast<__int128_t>(radius * radius) * axisSquared;
}

int64_t vbfCoordinate(double meters)
{
    if (!std::isfinite(meters) || std::abs(meters) > MAX_VBF_COORDINATE_MM / 1000)
        throw cRuntimeError("VBF coordinate must be finite and within 100 km of the local origin");
    return std::llround(meters * 1000);
}

bool hasTraceText(const cXMLElement& element)
{
    const auto text = element.getNodeValue();
    return text && std::string_view(text).find_first_not_of(" \t\r\n") != std::string_view::npos;
}

template<typename T>
T readDepthTraceNumber(const cXMLElement& element, const char *name)
{
    const auto attribute = element.getAttribute(name);
    if (!attribute || !*attribute)
        throw cRuntimeError("DBR depth trace requires '%s' at %s", name, element.getSourceLocation());
    const std::string_view text(attribute);
    T value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
        throw cRuntimeError("Invalid DBR depth trace '%s' at %s", name, element.getSourceLocation());
    return value;
}

} // namespace


Define_Module(UnderwaterForwarder);

void UnderwaterForwarder::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_TRANSPORT_LAYER && useLiveDepth) {
        auto adapter = getModuleByPath(par("depthAdapterModule").stringValue());
        if (!adapter || adapter == this || getContainingNode(adapter) != getContainingNode(this))
            throw cRuntimeError("Live DBR depth requires a same-node adapter");
        depthAdapterId = adapter->getId();
    }
    if (stage == INITSTAGE_TRANSPORT_LAYER && useLivePosition) {
        auto adapter = getModuleByPath(par("positionAdapterModule").stringValue());
        if (!adapter || adapter == this || getContainingNode(adapter) != getContainingNode(this))
            throw cRuntimeError("Live VBF position requires a same-node adapter");
        positionAdapterId = adapter->getId();
    }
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
    else if (mode == "vbf" || mode == "hhVbf") {
        algorithm = mode == "vbf" ? VBF : HH_VBF;
        vbfPosition = {vbfCoordinate(par("vbfX")), vbfCoordinate(par("vbfY")), vbfCoordinate(par("vbfZ"))};
        vbfTarget = {vbfCoordinate(par("vbfTargetX")), vbfCoordinate(par("vbfTargetY")), vbfCoordinate(par("vbfTargetZ"))};
        vbfPipeRadiusMm = par("vbfPipeRadiusMm").intValue();
        vbfRangeMm = par("vbfRangeMm").intValue();
        vbfSoundSpeed = par("vbfSoundSpeed").doubleValue();
        vbfDelayFactor = par("vbfDelayFactor").doubleValue();
        vbfThreshold = par("vbfThreshold").doubleValue();
        if (vbfPipeRadiusMm <= 0 || vbfPipeRadiusMm > MAX_VBF_COORDINATE_MM ||
            vbfRangeMm <= 0 || vbfRangeMm > MAX_VBF_COORDINATE_MM ||
            !std::isfinite(vbfSoundSpeed) || vbfSoundSpeed <= 0 ||
            !std::isfinite(vbfDelayFactor) || vbfDelayFactor <= 0 ||
            !std::isfinite(vbfThreshold) || vbfThreshold < 0 || vbfThreshold > 3)
            throw cRuntimeError("Invalid VBF pipe, range or holding-time parameters");
        if (algorithm == HH_VBF) {
            hhVbfRedundancyRadiusMm = par("hhVbfRedundancyRadiusMm").intValue();
            if (vbfPipeRadiusMm > vbfRangeMm || hhVbfRedundancyRadiusMm < 0 ||
                hhVbfRedundancyRadiusMm > vbfRangeMm)
                throw cRuntimeError("HH-VBF pipe and redundancy radii must be within radio range");
        }
        computeVbfHold(2, 0);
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
        configuredMaxPayload > UDP_MAX_BYTES - headerBytes() || configuredJitter < 0 ||
        (configuredJitter > 0 && static_cast<uint64_t>(configuredJitter) + 1 >= rng->intRandMax()) ||
        (algorithm != FLOODING && configuredJitter != 0) || remaining < 0 ||
        startTime < SIMTIME_ZERO || sendInterval <= SIMTIME_ZERO || maxAge <= SIMTIME_ZERO ||
        par("pendingCapacity").intValue() <= 0 || par("historyCapacity").intValue() <= 0 ||
        par("sinkCapacity").intValue() <= 0 || par("stopOperationTimeout").doubleValue() <= 0)
        throw cRuntimeError("Invalid underwater forwarding configuration");
    if (usesCoordinates() && remaining > 0 && vbfTarget == vbfPosition)
        throw cRuntimeError("VBF source and target positions must differ");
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
    useLiveDepth = par("useLiveDepth");
    const auto adapterPath = par("depthAdapterModule").stdstringValue();
    if ((useLiveDepth && adapterPath.empty()) || (!useLiveDepth && !adapterPath.empty()))
        throw cRuntimeError("Live DBR depth requires exactly one configured adapter");
    useLivePosition = par("useLivePosition");
    estimateInitialError = par("estimateInitialError").doubleValue();
    estimateErrorGrowth = par("estimateErrorGrowth").doubleValue();
    estimateErrorLimit = par("estimateErrorLimit").doubleValue();
    auto configuredNoFixCapacity = par("noFixCapacity").intValue();
    if (!std::isfinite(estimateInitialError) || estimateInitialError < 0 ||
        !std::isfinite(estimateErrorGrowth) || estimateErrorGrowth < 0 ||
        !std::isfinite(estimateErrorLimit) || estimateErrorLimit < -1 || configuredNoFixCapacity < 0)
        throw cRuntimeError("Invalid live estimate error model or no-fix capacity");
    noFixCapacity = configuredNoFixCapacity;
    const auto positionAdapterPath = par("positionAdapterModule").stdstringValue();
    const auto vbfFrame = par("vbfEstimateFrame").stdstringValue();
    if ((useLivePosition && positionAdapterPath.empty()) || (!useLivePosition && !positionAdapterPath.empty()))
        throw cRuntimeError("Live VBF position requires exactly one configured adapter");
    if (useLivePosition) {
        if (!usesCoordinates() || !relay || sink || remaining > 0 || vbfFrame.empty() || useLiveDepth)
            throw cRuntimeError("Live VBF position requires a dedicated VBF or HH-VBF relay and a frame");
    }
    else if (!vbfFrame.empty())
        throw cRuntimeError("A VBF estimate frame requires useLivePosition");
    loadDepthTrace();
    auto payload = par("payload").stdstringValue();
    sourcePayload.assign(payload.begin(), payload.end());
    timer = new cMessage("underwater forwarding");
    timer->setSchedulingPriority(1);
}

void UnderwaterForwarder::loadDepthTrace()
{
    const auto frame = par("dbrEstimateFrame").stdstringValue();
    const auto trace = par("dbrEstimateTrace").xmlValue();
    if (!trace || std::string_view(trace->getTagName()) != "depthTrace" || hasTraceText(*trace))
        throw cRuntimeError("Invalid DBR depth trace root");
    if (useLiveDepth) {
        if (algorithm != DBR || !relay || sink || remaining > 0 || frame.empty() ||
            !trace->getAttributes().empty() || trace->getFirstChild())
            throw cRuntimeError("Live DBR depth requires a dedicated relay, a frame and an empty trace");
        return;
    }
    if (frame.empty() && trace->getAttributes().empty() && !trace->getFirstChild())
        return;
    if (algorithm != DBR || !relay || sink || remaining > 0)
        throw cRuntimeError("A DBR depth trace requires a dedicated DBR relay");
    const auto traceFrame = trace->getAttribute("frameId");
    if (frame.empty() || !traceFrame || frame != traceFrame || trace->getAttributes().size() != 1 || !trace->getFirstChild())
        throw cRuntimeError("DBR depth trace requires a matching nonempty frame and at least one row");

    constexpr size_t MAX_DEPTH_UPDATES = 10000;
    const auto maxTick = static_cast<uint64_t>(SimTime::getMaxTime().raw());
    for (auto row = trace->getFirstChild(); row; row = row->getNextSibling()) {
        const auto tag = std::string_view(row->getTagName());
        if ((tag != "estimate" && tag != "withdraw") || row->getFirstChild() || hasTraceText(*row) ||
            row->getAttributes().size() != (tag == "estimate" ? 3 : 1))
            throw cRuntimeError("Invalid DBR depth trace row at %s", row->getSourceLocation());
        if (depthUpdates.size() == MAX_DEPTH_UPDATES)
            throw cRuntimeError("DBR depth trace exceeds %zu rows", MAX_DEPTH_UPDATES);
        const auto tick = readDepthTraceNumber<uint64_t>(*row, "timeNs");
        if (tick > maxTick || (!depthUpdates.empty() && tick <= static_cast<uint64_t>(depthUpdates.back().time.raw())))
            throw cRuntimeError("DBR depth trace times must be representable and increase strictly at %s", row->getSourceLocation());
        DepthUpdate update{SimTime::fromRaw(tick), std::nullopt};
        if (tag == "estimate") {
            const auto expiry = readDepthTraceNumber<uint64_t>(*row, "validUntilNs");
            if (expiry <= tick || expiry > maxTick)
                throw cRuntimeError("Invalid exclusive validity in DBR depth trace at %s", row->getSourceLocation());
            update.estimate = DepthEstimate{readDepthTraceNumber<uint32_t>(*row, "depthMm"), SimTime::fromRaw(expiry)};
        }
        depthUpdates.push_back(update);
    }
}

void UnderwaterForwarder::applyDepthUpdates(simtime_t now)
{
    while (nextDepthUpdate < depthUpdates.size() && depthUpdates[nextDepthUpdate].time <= now) {
        activeDepthEstimate = depthUpdates[nextDepthUpdate++].estimate;
        if (!activeDepthEstimate) {
            estimateDiscards += pending.size();
            pending.clear();
        }
    }
    if (activeDepthEstimate && activeDepthEstimate->expiry <= now)
        activeDepthEstimate.reset();
}

void UnderwaterForwarder::handleStartOperation(LifecycleOperation *)
{
    auto interfaceTable = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
    acousticInterface = interfaceTable->findInterfaceByName(par("acousticInterface").stringValue());
    auto minimumMtu = std::max(IPV4_MIN_MTU, IPV4_UDP_BYTES + headerBytes());
    if (acousticInterface == nullptr || acousticInterface->getMtu() < minimumMtu)
        throw cRuntimeError("Underwater forwarding requires an IPv4 interface with at least %d B MTU", minimumMtu);
    if (gate("observationOut")->isConnected() && (!sink || algorithm != DBR))
        throw cRuntimeError("Underwater observation output requires a DBR sink");
    const auto sourceSize = remaining > 0 ? buildSourcePayload(originId, nextSequence, simTime(), sourcePayload).size() : 0;
    if (sourceSize > std::min(maxPayloadBytes,
            static_cast<size_t>(acousticInterface->getMtu() - IPV4_UDP_BYTES - headerBytes())))
        throw cRuntimeError("Underwater forwarding source payload exceeds the configured IPv4 budget");
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(port);
    socket.setBroadcast(true);
    socket.setTimeToLive(1);
    accepting = true;
    if (remaining > 0)
        sourceDue = std::max(startTime, simTime());
    applyDepthUpdates(simTime());
    scheduleNext();
}

void UnderwaterForwarder::clearState()
{
    accepting = false;
    cancelEvent(timer);
    sourceDue.reset();
    if (useLiveDepth)
        activeDepthEstimate.reset();
    if (useLivePosition)
        activePositionEstimate.reset();
    stoppedDiscards += pending.size();
    pending.clear();
    stoppedDiscards += noFixPackets.size();
    noFixPackets.clear();
    forwarded.clear();
    delivered.clear();
}

void UnderwaterForwarder::updateLiveDepth(uint32_t newDepthMm, simtime_t exclusiveExpiry)
{
    const auto caller = getSimulation()->getContextModule();
    Enter_Method_Silent();
    if (!useLiveDepth || depthAdapterId == -1 || !caller || caller->getId() != depthAdapterId)
        throw cRuntimeError("Unauthorized live DBR depth producer");
    if (!accepting)
        return;
    if (exclusiveExpiry <= simTime())
        throw cRuntimeError("Live DBR depth expiry must be in the future");
    expire();
    if (!activeDepthEstimate || activeDepthEstimate->depthMm != newDepthMm ||
        activeDepthEstimate->expiry != exclusiveExpiry) {
        activeDepthEstimate = DepthEstimate{newDepthMm, exclusiveExpiry};
    }
    estimateDelivered = simTime();
    resumeNoFixPackets();
    scheduleNext();
}

void UnderwaterForwarder::withdrawLiveDepth()
{
    const auto caller = getSimulation()->getContextModule();
    Enter_Method_Silent();
    if (!useLiveDepth || depthAdapterId == -1 || !caller || caller->getId() != depthAdapterId)
        throw cRuntimeError("Unauthorized live DBR depth producer");
    if (!accepting)
        return;
    expire();
    activeDepthEstimate.reset();
    estimateDiscards += pending.size();
    pending.clear();
    scheduleNext();
}

void UnderwaterForwarder::updateLivePosition(const std::array<int64_t, 3>& newPositionMm, simtime_t exclusiveExpiry)
{
    const auto caller = getSimulation()->getContextModule();
    Enter_Method_Silent();
    if (!useLivePosition || positionAdapterId == -1 || !caller || caller->getId() != positionAdapterId)
        throw cRuntimeError("Unauthorized live VBF position producer");
    if (!accepting)
        return;
    if (exclusiveExpiry <= simTime())
        throw cRuntimeError("Live VBF position expiry must be in the future");
    for (auto coordinate : newPositionMm)
        if (std::abs(coordinate) > MAX_VBF_COORDINATE_MM)
            throw cRuntimeError("Live VBF position must be within 100 km of the local origin");
    expire();
    if (!activePositionEstimate || activePositionEstimate->positionMm != newPositionMm ||
        activePositionEstimate->expiry != exclusiveExpiry) {
        activePositionEstimate = PositionEstimate{newPositionMm, exclusiveExpiry};
    }
    estimateDelivered = simTime();
    resumeNoFixPackets();
    scheduleNext();
}

void UnderwaterForwarder::withdrawLivePosition()
{
    const auto caller = getSimulation()->getContextModule();
    Enter_Method_Silent();
    if (!useLivePosition || positionAdapterId == -1 || !caller || caller->getId() != positionAdapterId)
        throw cRuntimeError("Unauthorized live VBF position producer");
    if (!accepting)
        return;
    expire();
    activePositionEstimate.reset();
    estimateDiscards += pending.size();
    pending.clear();
    scheduleNext();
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
    return first.created == second.created && first.payload == second.payload &&
           first.source == second.source && first.target == second.target;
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

simtime_t UnderwaterForwarder::computeVbfHold(long double suitability, long double distanceMm) const
{
    auto distanceHold = std::max(0.L, vbfRangeMm - distanceMm) / (1000.L * vbfSoundSpeed);
    auto ticks = roundToEven(1e9L * (std::sqrt(suitability) * vbfDelayFactor + distanceHold));
    if (!std::isfinite(ticks) || ticks >= 0x1p63L)
        throw cRuntimeError("VBF holding time exceeds the simulation time range");
    return SimTime::fromRaw(static_cast<int64_t>(ticks));
}

std::optional<UnderwaterForwarder::Record> UnderwaterForwarder::decode(const Packet& packet)
{
    auto header = headerBytes();
    auto bits = packet.getDataLength().get<b>();
    auto ipv4Budget = acousticInterface->getMtu() - IPV4_UDP_BYTES - header;
    if (packet.hasBitError() || bits < header * 8 || bits % 8 != 0 || ipv4Budget < 0 ||
        static_cast<uint64_t>(bits / 8 - header) > std::min(maxPayloadBytes, static_cast<size_t>(ipv4Budget)))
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
        readUnsigned(bytes, header - 2, 2) != bytes.size() - header)
        return std::nullopt;
    auto creation = SimTime::fromRaw(created);
    if (maxAge > SimTime::getMaxTime() - creation)
        return std::nullopt;
    Record result{{static_cast<uint32_t>(origin), readUnsigned(bytes, 8, 8)},
        static_cast<uint16_t>(readUnsigned(bytes, 2, 2)), 0,
        creation, creation + maxAge, {bytes.begin() + header, bytes.end()}};
    if (usesCoordinates()) {
        size_t offset = 24;
        for (auto position : {&result.source, &result.target, &result.forwarder}) {
            for (auto& coordinate : *position) {
                auto wireValue = static_cast<int64_t>(readUnsigned(bytes, offset, 4));
                coordinate = wireValue >= 0x80000000LL ? wireValue - 0x100000000LL : wireValue;
                if (std::abs(coordinate) > MAX_VBF_COORDINATE_MM)
                    return std::nullopt;
                offset += 4;
            }
        }
        if (result.source == result.target || result.forwarder == result.target ||
            (algorithm == HH_VBF && result.target != vbfTarget))
            return std::nullopt;
        if (algorithm == VBF &&
            !inVbfPipe(difference(result.forwarder, result.source), difference(result.target, result.source), vbfPipeRadiusMm))
            return std::nullopt;
    }
    else
        result.previousDepthMm = readUnsigned(bytes, 24, 4);
    return result;
}

void UnderwaterForwarder::rememberForwardingDecision(const Record& record)
{
    if (forwarded.size() == historyCapacity) {
        forwarded.pop_front();
        historyEvictions++;
    }
    forwarded.emplace_back(record.id, record.expiry);
}

void UnderwaterForwarder::submit(const Record& record, uint16_t budget, uint32_t localDepthMm, const Position& localPositionMm)
{
    std::vector<uint8_t> bytes;
    bytes.reserve(headerBytes() + record.payload.size());
    bytes.push_back(1);
    bytes.push_back(algorithm);
    appendUnsigned(bytes, budget, 2);
    appendUnsigned(bytes, record.id.first, 4);
    appendUnsigned(bytes, record.id.second, 8);
    appendUnsigned(bytes, record.created.raw(), 8);
    if (usesCoordinates()) {
        for (const auto position : std::array<const Position *, 3>{&record.source, &record.target, &localPositionMm})
            for (auto coordinate : *position)
                appendUnsigned(bytes, static_cast<uint32_t>(coordinate), 4);
    }
    else
        appendUnsigned(bytes, localDepthMm, 4);
    appendUnsigned(bytes, record.payload.size(), 2);
    bytes.insert(bytes.end(), record.payload.begin(), record.payload.end());
    auto packet = std::make_unique<Packet>("underwater observation", makeShared<BytesChunk>(std::move(bytes)));
    packet->addTag<InterfaceReq>()->setInterfaceId(acousticInterface->getInterfaceId());
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    rememberForwardingDecision(record);
    emit(packetSentSignal, packet.get());
    socket.sendTo(packet.release(), Ipv4Address::ALLONES_ADDRESS, port);
}

void UnderwaterForwarder::expire()
{
    auto now = simTime();
    applyDepthUpdates(now);
    if (activePositionEstimate && activePositionEstimate->expiry <= now)
        activePositionEstimate.reset();
    for (auto it = pending.begin(); it != pending.end();) {
        if (it->second.record.expiry <= now) {
            it = pending.erase(it);
            expired++;
        }
        // A pending decision retains the fix from admission. Reclaim its slot
        // before any new observation or fix can use the pending table.
        else if ((it->second.estimateExpiry && *it->second.estimateExpiry <= now) ||
                 (it->second.estimateDelivered && !withinErrorLimit(*it->second.estimateDelivered))) {
            it = pending.erase(it);
            estimateDiscards++;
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
    for (auto it = noFixPackets.begin(); it != noFixPackets.end();) {
        if (it->second.first <= now) {
            it = noFixPackets.erase(it);
            expired++;
        }
        else
            ++it;
    }
    forwarded.erase(std::remove_if(forwarded.begin(), forwarded.end(),
        [now](const auto& entry) { return entry.second <= now; }), forwarded.end());
}

void UnderwaterForwarder::scheduleNext()
{
    auto due = sourceDue;
    if (nextDepthUpdate < depthUpdates.size() && (!due || depthUpdates[nextDepthUpdate].time < *due))
        due = depthUpdates[nextDepthUpdate].time;
    if (activeDepthEstimate && (!due || activeDepthEstimate->expiry < *due))
        due = activeDepthEstimate->expiry;
    if (activePositionEstimate && (!due || activePositionEstimate->expiry < *due))
        due = activePositionEstimate->expiry;
    for (const auto& entry : pending) {
        auto candidate = std::min(entry.second.due, entry.second.record.expiry);
        if (entry.second.estimateExpiry)
            candidate = std::min(candidate, *entry.second.estimateExpiry);
        if (!due || candidate < *due)
            due = candidate;
    }
    for (const auto& entry : noFixPackets)
        if (!due || entry.second.first < *due)
            due = entry.second.first;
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
        auto payload = buildSourcePayload(originId, nextSequence, now, sourcePayload);
        if (payload.size() > std::min(maxPayloadBytes,
                static_cast<size_t>(acousticInterface->getMtu() - IPV4_UDP_BYTES - headerBytes())))
            throw cRuntimeError("Underwater forwarding source payload exceeds the configured IPv4 budget");
        Record record{{originId, nextSequence++}, initialHopBudget, depthMm, now, now + maxAge, std::move(payload)};
        record.source = vbfPosition;
        record.target = vbfTarget;
        submit(record, initialHopBudget, depthMm, vbfPosition);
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
        auto candidate = std::move(next->second);
        pending.erase(next);
        if (algorithm == VBF) {
            auto additional = std::min(candidate.forwarders.size() - 1, static_cast<size_t>(std::numeric_limits<int>::max()));
            auto threshold = std::ldexp(vbfThreshold, -static_cast<int>(additional));
            // An exact zero stays below any positive threshold even if scaling underflows.
            bool belowThreshold = candidate.minimumSuitability == 0 ? vbfThreshold > 0 : candidate.minimumSuitability < threshold;
            if (candidate.vbfHistoryFull || !belowThreshold) {
                rememberForwardingDecision(candidate.record);
                cancelled++;
                continue;
            }
        }
        submit(candidate.record, candidate.record.remainingHops - 1, candidate.localDepthMm, candidate.localPositionMm);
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
    if ((noFixCapacity > 0 || estimateErrorLimit >= 0) && (useLiveDepth || useLivePosition) &&
        !liveEstimateUsable() && pending.find(record->id) == pending.end()) {
        if (usesCoordinates() && (addresses->getSrcAddress().getType() != L3Address::IPv4 ||
                                  addresses->getSrcAddress().isUnspecified())) {
            wrongIngress++;
            return;
        }
        if (std::any_of(forwarded.begin(), forwarded.end(), [&](const auto& entry) { return entry.first == record->id; })) {
            duplicate++;
            return;
        }
        estimateUnavailable++;
        auto held = noFixPackets.find(record->id);
        if (held != noFixPackets.end()) {
            auto previous = decode(*held->second.second);
            if (previous && !sameContent(*previous, *record))
                conflict++;
            else
                duplicate++;
        }
        else if (relay && record->remainingHops > 0 && noFixCapacity > 0) {
            if (noFixPackets.size() == noFixCapacity)
                noFixFull++;
            else {
                noFixPackets.emplace(record->id, std::make_pair(record->expiry, std::move(owned)));
                scheduleNext();
            }
        }
        return;
    }
    auto pendingEntry = pending.find(record->id);
    auto localDepthMm = depthMm;
    if (useLiveDepth || !depthUpdates.empty()) {
        if (pendingEntry != pending.end())
            localDepthMm = pendingEntry->second.localDepthMm;
        else if (activeDepthEstimate)
            localDepthMm = activeDepthEstimate->depthMm;
        else {
            estimateUnavailable++;
            return;
        }
    }
    int64_t progressMm = static_cast<int64_t>(record->previousDepthMm) - localDepthMm;
    if (algorithm == DBR && std::abs(progressMm) > dbrRangeMm) {
        outOfRange++;
        return;
    }
    auto deliveredEntry = delivered.find(record->id);
    if ((pendingEntry != pending.end() && !sameContent(pendingEntry->second.record, *record)) ||
        (deliveredEntry != delivered.end() && !sameContent(deliveredEntry->second, *record))) {
        conflict++;
        return;
    }
    long double suitability = 0;
    long double distanceMm = 0;
    int64_t projectedProgress = 0;
    Ipv4Address vbfPeer;
    Position localPositionMm = vbfPosition;
    if (usesCoordinates()) {
        const auto& peer = addresses->getSrcAddress();
        if (peer.getType() != L3Address::IPv4 || peer.isUnspecified()) {
            wrongIngress++;
            return;
        }
        vbfPeer = peer.toIpv4();
        if (useLivePosition) {
            if (pendingEntry != pending.end())
                localPositionMm = pendingEntry->second.localPositionMm;
            else if (activePositionEstimate)
                localPositionMm = activePositionEstimate->positionMm;
            else {
                estimateUnavailable++;
                return;
            }
        }
        const auto hop = difference(localPositionMm, record->forwarder);
        const auto toward = difference(record->target, record->forwarder);
        const auto hopSquared = dot(hop, hop);
        if (algorithm == HH_VBF && pendingEntry != pending.end()) {
            // An alternate forwarder may be closer to the target than this listener.
            if (!pendingEntry->second.forwarders.count(vbfPeer) &&
                hopSquared <= vbfRangeMm * vbfRangeMm &&
                crossNormSquared(hop, toward) <=
                    static_cast<__int128_t>(hhVbfRedundancyRadiusMm * hhVbfRedundancyRadiusMm) * dot(toward, toward)) {
                rememberForwardingDecision(pendingEntry->second.record);
                pending.erase(pendingEntry);
                cancelled++;
                scheduleNext();
            }
            duplicate++;
            return;
        }
        const auto& pipeStart = algorithm == HH_VBF ? record->forwarder : record->source;
        const auto axis = difference(record->target, pipeStart);
        const auto offset = difference(localPositionMm, pipeStart);
        if (hopSquared > vbfRangeMm * vbfRangeMm || !inVbfPipe(offset, axis, vbfPipeRadiusMm)) {
            outOfRange++;
            return;
        }
        projectedProgress = dot(hop, toward);
        const auto progress = projectedProgress / std::sqrt(static_cast<long double>(dot(toward, toward)));
        suitability = std::max(0.L, (vbfRangeMm - progress) / vbfRangeMm);
        if (algorithm == VBF) {
            const auto transverse = std::sqrt(static_cast<long double>(crossNormSquared(offset, axis)) / dot(axis, axis));
            suitability = transverse / vbfPipeRadiusMm + suitability;
        }
        distanceMm = std::sqrt(static_cast<long double>(hopSquared));
        if (pendingEntry != pending.end()) {
            auto& candidate = pendingEntry->second;
            if (!candidate.forwarders.count(vbfPeer)) {
                if (candidate.forwarders.size() == historyCapacity)
                    candidate.vbfHistoryFull = true;
                else {
                    candidate.forwarders.insert(vbfPeer);
                    candidate.minimumSuitability = std::min(candidate.minimumSuitability, suitability);
                }
            }
            duplicate++;
            return;
        }
    }
    bool seenDelivery = deliveredEntry != delivered.end();
    if (sink && !seenDelivery && (!usesCoordinates() || localPositionMm == record->target)) {
        if (delivered.size() == sinkCapacity) {
            sinkFull++;
            return;
        }
        delivered.emplace(record->id, *record);
        sinkUnique++;
        if (gate("observationOut")->isConnected())
            send(new UnderwaterObservationIndication(record->id.first, record->id.second, record->created,
                                                      record->expiry, record->payload), "observationOut");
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
    if (usesCoordinates() && (projectedProgress <= 0 || localPositionMm == record->target))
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
    else if (usesCoordinates())
        delay = computeVbfHold(suitability, distanceMm);
    else if (jitterNs != 0) {
        if (jitterNs > static_cast<uint64_t>(SimTime::getMaxTime().raw() - now.raw()))
            throw cRuntimeError("Flooding jitter exceeds remaining simulation time");
        delay = SimTime::fromRaw(rng->intRand(jitterNs + 1));
        jitterDraws++;
    }
    if (delay > SimTime::getMaxTime() - now)
        throw cRuntimeError("Underwater forwarding delay exceeds remaining simulation time");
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
    Pending candidate{std::move(*record), due, suitability, {}, false, localDepthMm, localPositionMm, std::nullopt, std::nullopt};
    if ((useLiveDepth || useLivePosition) && estimateErrorLimit >= 0)
        candidate.estimateDelivered = estimateDelivered;
    if (activeDepthEstimate)
        candidate.estimateExpiry = activeDepthEstimate->expiry;
    else if (activePositionEstimate)
        candidate.estimateExpiry = activePositionEstimate->expiry;
    if (usesCoordinates())
        candidate.forwarders.insert(vbfPeer);
    pending.emplace(id, std::move(candidate));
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
    if (useLiveDepth || useLivePosition || !depthUpdates.empty()) {
        recordScalar("estimateUnavailable", estimateUnavailable);
        recordScalar("estimateDiscards", estimateDiscards);
    }
    recordScalar("pending", pending.size());
    if (noFixCapacity > 0) {
        recordScalar("noFixFull", noFixFull);
        recordScalar("noFixHeld", noFixPackets.size());
    }
}

bool UnderwaterForwarder::withinErrorLimit(simtime_t deliveredAt) const
{
    return estimateErrorLimit < 0 || estimateInitialError + estimateErrorGrowth * (simTime() - deliveredAt).dbl() <= estimateErrorLimit;
}

bool UnderwaterForwarder::liveEstimateUsable() const
{
    if ((useLiveDepth && (!activeDepthEstimate || activeDepthEstimate->expiry <= simTime())) ||
        (useLivePosition && (!activePositionEstimate || activePositionEstimate->expiry <= simTime())))
        return false;
    return withinErrorLimit(estimateDelivered);
}

void UnderwaterForwarder::resumeNoFixPackets()
{
    while (!noFixPackets.empty() && liveEstimateUsable()) {
        auto it = noFixPackets.begin();
        auto packet = std::move(it->second.second);
        noFixPackets.erase(it);
        socketDataArrived(&socket, packet.release());
    }
}

} // namespace inet
