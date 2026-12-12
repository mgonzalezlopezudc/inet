//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/dtn/BundleProtocolAgent.h"
#include "inet/applications/dtn/BundleUdpCla.h"

#include <algorithm>
#include <limits>
#include <memory>
#include <set>
#include <stdexcept>

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"

namespace inet::dtn {

Define_Module(BundleProtocolAgent);

BundleProtocolAgent::~BundleProtocolAgent()
{
    cancelAndDelete(expiryTimer);
}

void BundleProtocolAgent::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const auto configuredSource = BundleEncoding::normalizeEndpoint(par("sourceEid").stringValue(), true);
        const auto offset = par("epochOffsetMs").intValue();
        const auto maxRecords = par("maxRecords").intValue();
        const auto maxTombstones = par("maxTombstones").intValue();
        const auto maxStoredBytes = par("maxStoredBytes").intValue();
        const auto reassemblyBudget = par("maxReassemblyBytes").intValue();
        const auto reassemblyLimit = par("maxReassemblies").intValue();
        const auto fragmentPayload = par("fragmentPayloadBytes").intValue();
        if (!configuredSource || offset <= 0 ||
            maxRecords <= 0 || maxTombstones <= 0 || maxStoredBytes <= 0 || reassemblyBudget < 0 ||
            (reassemblyBudget > 0 && reassemblyLimit <= 0) || fragmentPayload < 0 ||
            fragmentPayload > static_cast<int64_t>(BundleEncoding::MAX_BUNDLE_BYTES))
            throw cRuntimeError("Invalid bundle agent configuration");
        maxReassemblyBytes = reassemblyBudget;
        if (maxReassemblyBytes)
            maxReassemblies = reassemblyLimit;
        fragmentPayloadBytes = fragmentPayload;
        forwardFragments = par("forwardFragments");
        sourceEid = *configuredSource;
        if (SimTime::getScaleExp() > -3)
            throw cRuntimeError("Simulation resolution cannot represent one millisecond");
        epochOffsetMs = offset;
        ticksPerMs = SimTime(1, SIMTIME_MS).raw();
        if (epochOffsetMs > std::numeric_limits<uint64_t>::max() - SimTime::getMaxTime().raw() / ticksPerMs)
            throw cRuntimeError("DTN epoch exceeds the time domain");
        store.emplace(maxRecords, maxTombstones, maxStoredBytes);
        const char *claPath = par("udpClaModule").stringValue();
        if (*claPath != 0)
            udpCla = check_and_cast<BundleUdpCla *>(getModuleByPath(claPath));
        if (udpCla) {
            const auto copies = udpCla->par("sprayCopies").intValue();
            if (copies < 0 || copies > UINT16_MAX || (copies != 0 && SimTime::getScaleExp() != -9))
                throw cRuntimeError("Spray-and-Wait requires a 16-bit credit budget and nanosecond simulation ticks");
            initialCredits = copies;
            if (initialCredits && (fragmentPayloadBytes || forwardFragments))
                throw cRuntimeError("Spray-and-Wait requires whole bundles");
        }
        expiryTimer = new cMessage("bundle expiry");
        expiryTimer->setSchedulingPriority(1);

        producerIds = cStringTokenizer(par("producerIds").stringValue()).asVector();
        const auto serviceEids = cStringTokenizer(par("localServiceEids").stringValue()).asVector();
        if (gateSize("producerIn") != gateSize("producerOut") || gateSize("registrationIn") != gateSize("consumerOut") ||
            producerIds.size() != static_cast<size_t>(gateSize("producerIn")) ||
            serviceEids.size() != static_cast<size_t>(gateSize("registrationIn")))
            throw cRuntimeError("Bundle agent gate arrays do not match configured producers and services");
        if (std::set<std::string>(producerIds.begin(), producerIds.end()).size() != producerIds.size())
            throw cRuntimeError("Duplicate bundle producer ID");
        for (size_t i = 0; i < serviceEids.size(); ++i) {
            const auto eid = BundleEncoding::normalizeEndpoint(serviceEids[i], false);
            if (!eid || !BundleEncoding::isSameNode(*eid, sourceEid) ||
                !services.emplace(*eid, Service{static_cast<int>(i)}).second)
                throw cRuntimeError("Invalid or duplicate local service EID: %s", serviceEids[i].c_str());
        }
    }
}

uint64_t BundleProtocolAgent::getCurrentDtnTime() const
{
    return epochOffsetMs + simTime().raw() / ticksPerMs;
}

bool BundleProtocolAgent::isRepresentableExpiry(uint64_t expiryMs) const
{
    return expiryMs >= epochOffsetMs && expiryMs - epochOffsetMs <= SimTime::getMaxTime().raw() / ticksPerMs;
}

bool BundleProtocolAgent::isUnknownLocalService(const std::string& destination) const
{
    return BundleEncoding::isSameNode(destination, sourceEid) && services.find(destination) == services.end();
}

void BundleProtocolAgent::purgeExpired(uint64_t nowMs)
{
    for (auto entry = reassemblies.begin(); entry != reassemblies.end();) {
        if (entry->second.expiry <= nowMs) {
            reassemblyBytes -= entry->second.adu.size();
            entry = reassemblies.erase(entry);
        }
        else
            ++entry;
    }
    if (auto next = store->getNextExpiry(); next && *next <= nowMs) {
        const auto bytesBefore = store->getByteCount();
        expired += store->expire(nowMs);
        expiredBytes += bytesBefore - store->getByteCount();
        for (auto entry = pendingLocalDelivery.begin(); entry != pendingLocalDelivery.end();) {
            if (!store->containsRecord(entry->first))
                entry = pendingLocalDelivery.erase(entry);
            else
                ++entry;
        }
        for (auto entry = forwardingRecords.begin(); entry != forwardingRecords.end();) {
            if (!store->containsRecord(entry->first))
                entry = forwardingRecords.erase(entry);
            else
                ++entry;
        }
    }
}

void BundleProtocolAgent::scheduleExpiry()
{
    auto next = store->getNextExpiry();
    for (const auto& entry : reassemblies)
        if (!next || entry.second.expiry < *next)
            next = entry.second.expiry;
    if (!next) {
        cancelEvent(expiryTimer);
        return;
    }
    const auto raw = (*next - epochOffsetMs) * ticksPerMs;
    const auto expiry = SimTime::fromRaw(raw);
    if (!expiryTimer->isScheduled() || expiryTimer->getArrivalTime() != expiry)
        rescheduleAt(expiry, expiryTimer);
}

void BundleProtocolAgent::clearVolatileState()
{
    purgeExpired(getCurrentDtnTime());
    stoppedDiscards += store->getRecordCount();
    store->clear();
    pendingLocalDelivery.clear();
    forwardingRecords.clear();
    reassemblies.clear();
    reassemblyBytes = 0;
    for (auto& service : services)
        service.second.active = false;
    cancelEvent(expiryTimer);
    notifyForwardingChange();
}

void BundleProtocolAgent::notifyForwardingChange()
{
    if (udpCla)
        udpCla->forwardingRecordsChanged();
}

const std::map<BundleIdentity, BundleProtocolAgent::ForwardingRecord>& BundleProtocolAgent::getForwardingRecords()
{
    Enter_Method_Silent();
    if (isUp()) {
        purgeExpired(getCurrentDtnTime());
        scheduleExpiry();
    }
    return forwardingRecords;
}

Ptr<const BytesChunk> BundleProtocolAgent::prepareForwardingData(const BundleIdentity& identity) const
{
    Enter_Method_Silent();
    const auto wire = store->findWire(identity);
    if (!wire)
        throw cRuntimeError("A forwarding bundle is missing from the store");
    const auto& record = forwardingRecords.at(identity);
    if (!record.ageBlock)
        return makeShared<BytesChunk>(*wire);
    const auto admittedAt = epochOffsetMs + record.admissionTime.raw() / ticksPerMs;
    const auto updated = BundleEncoding::advanceAge(*wire, *record.ageBlock, getCurrentDtnTime() - admittedAt);
    return updated ? makeShared<BytesChunk>(*updated) : nullptr;
}

void BundleProtocolAgent::recordUdpDisposition(bool submitted)
{
    Enter_Method_Silent();
    if (submitted)
        ++udpSubmitted;
    else
        ++udpRefused;
}

void BundleProtocolAgent::sendResult(const BundleRequest& request, BundleRequestOutcome outcome, const BundleIdentity *identity)
{
    auto result = new BundleRequestResult("bundle request result");
    result->setRequestId(request.getRequestId());
    result->setOutcome(outcome);
    if (identity) {
        result->setSource(identity->source.c_str());
        result->setCreationMs(identity->creationMs);
        result->setSequence(identity->sequence);
    }
    else
        ++refused;
    send(result, "producerOut", request.getArrivalGate()->getIndex());
}

void BundleProtocolAgent::handleRequest(const BundleRequest& request, uint64_t nowMs)
{
    const auto index = request.getArrivalGate()->getIndex();
    if (producerIds.at(index) != request.getProducerId()) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    if (lastCreationMs == nowMs && lastSequence == std::numeric_limits<uint64_t>::max()) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    const uint64_t sequence = lastCreationMs == nowMs ? lastSequence + 1 : 0;
    const auto destination = BundleEncoding::normalizeEndpoint(request.getDestination(), false);
    if (!destination || isUnknownLocalService(*destination)) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    const BundlePrimaryBlock primary{*destination, sourceEid, nowMs, sequence, request.getLifetimeMs()};
    if (primary.lifetimeMs >= UINT64_MAX - primary.creationMs ||
        !isRepresentableExpiry(primary.creationMs + primary.lifetimeMs + 1)) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    const size_t length = request.getAduArraySize();
    if (fragmentPayloadBytes && length > fragmentPayloadBytes && !services.count(primary.destination)) {
        originateFragments(request, primary, nowMs);
        return;
    }
    size_t wireBytes;
    try {
        wireBytes = BundleEncoding::getEncodedSize(primary, length);
    }
    catch (const std::length_error&) {
        sendResult(request, BUNDLE_UNSUPPORTED);
        return;
    }
    if (!store->hasCapacity(wireBytes)) {
        sendResult(request, BUNDLE_FULL);
        return;
    }
    std::vector<uint8_t> adu(length);
    for (size_t i = 0; i < length; ++i)
        adu[i] = request.getAdu(i);
    const auto result = store->admit(BundleEncoding::encode(primary, adu), nowMs);
    if (!result.acceptedIdentity) {
        sendResult(request, result.outcome == BundleStore::Admission::FULL ? BUNDLE_FULL : BUNDLE_INVALID);
        return;
    }
    lastCreationMs = nowMs;
    lastSequence = sequence;
    sendResult(request, BUNDLE_ACCEPTED, &*result.acceptedIdentity);
    const auto creditExpiry = initialCredits ?
        SimTime::fromRaw((primary.creationMs + primary.lifetimeMs + 1 - epochOffsetMs) * ticksPerMs) : SIMTIME_ZERO;
    handleAccepted(*result.acceptedIdentity, primary.destination, nowMs, std::nullopt, initialCredits, creditExpiry);
}

void BundleProtocolAgent::originateFragments(const BundleRequest& request, const BundlePrimaryBlock& primary, uint64_t nowMs)
{
    const size_t total = request.getAduArraySize();
    const size_t count = (total - 1) / fragmentPayloadBytes + 1;
    if (!store->hasCapacity(total, count)) {
        sendResult(request, BUNDLE_FULL);
        return;
    }
    size_t wireBytes = 0;
    try {
        for (size_t offset = 0; offset < total;) {
            const auto length = std::min(fragmentPayloadBytes, total - offset);
            const auto size = BundleEncoding::getEncodedSize(primary, length, BundleDecodeResult::Fragment{offset, total});
            if (size > SIZE_MAX - wireBytes || !store->hasCapacity(wireBytes + size, count)) {
                sendResult(request, BUNDLE_FULL);
                return;
            }
            wireBytes += size;
            offset += length;
        }
    }
    catch (const std::length_error&) {
        sendResult(request, BUNDLE_UNSUPPORTED);
        return;
    }
    std::vector<std::vector<uint8_t>> wires;
    wires.reserve(count);
    for (size_t offset = 0; offset < total;) {
        std::vector<uint8_t> payload(std::min(fragmentPayloadBytes, total - offset));
        for (size_t i = 0; i < payload.size(); ++i)
            payload[i] = request.getAdu(offset + i);
        wires.push_back(BundleEncoding::encode(primary, payload, BundleDecodeResult::Fragment{offset, total}));
        offset += payload.size();
    }
    std::vector<BundleIdentity> identities;
    const auto admission = store->admitFragmentSet(std::move(wires), nowMs, identities);
    if (admission != BundleStore::Admission::ACCEPTED) {
        sendResult(request, admission == BundleStore::Admission::FULL ? BUNDLE_FULL : BUNDLE_INVALID);
        return;
    }
    lastCreationMs = primary.creationMs;
    lastSequence = primary.sequence;
    const BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    sendResult(request, BUNDLE_ACCEPTED, &identity);
    for (const auto& fragment : identities)
        handleAccepted(fragment, primary.destination, nowMs);
}

void BundleProtocolAgent::handleRegistration(const BundleRegistration& registration, uint64_t nowMs)
{
    const auto index = registration.getArrivalGate()->getIndex();
    const auto endpoint = BundleEncoding::normalizeEndpoint(registration.getEndpoint(), false);
    auto service = endpoint ? services.find(*endpoint) : services.end();
    const bool ok = service != services.end() && service->second.gateIndex == index &&
                    service->second.active != registration.getActive();
    auto result = new BundleRegistrationResult("bundle registration result");
    result->setEndpoint(registration.getEndpoint());
    result->setAccepted(ok);
    send(result, "consumerOut", index);
    if (!ok)
        return;
    service->second.active = registration.getActive();
    if (service->second.active) {
        for (auto entry = pendingLocalDelivery.begin(); entry != pendingLocalDelivery.end();) {
            if (entry->second == service->first) {
                deliver(entry->first, index, nowMs);
                entry = pendingLocalDelivery.erase(entry);
            }
            else
                ++entry;
        }
        for (auto& [identity, assembly] : reassemblies)
            if (assembly.destination == service->first && !assembly.delivered && assembly.filled == assembly.totalLength)
                deliverReassembly(identity, assembly, index);
    }
}

void BundleProtocolAgent::handleIncoming(Packet& packet, uint64_t nowMs)
{
    if (initialCredits || packet.hasBitError() || packet.getDataLength().get<b>() % 8 != 0 ||
        packet.getByteLength() > BundleEncoding::MAX_BUNDLE_BYTES) {
        ++refused;
        return;
    }
    Ptr<const BytesChunk> bytes;
    try {
        bytes = packet.peekDataAsBytes();
    }
    catch (const cRuntimeError&) {
        ++refused;
        return;
    }
    const auto decoded = BundleEncoding::decode(bytes->getBytes(), nowMs, BundleEncoding::MAX_BUNDLE_BYTES,
                                                maxReassemblyBytes || forwardFragments);
    if (decoded.status != BundleDecodeStatus::ACCEPTED || !isRepresentableExpiry(decoded.expiryMs) ||
        isUnknownLocalService(decoded.primary.destination)) {
        ++refused;
        return;
    }
    if (decoded.fragment && services.count(decoded.primary.destination)) {
        acceptFragment(bytes->getBytes(), decoded);
        return;
    }
    if (decoded.fragment && !forwardFragments) {
        ++refused;
        return;
    }
    const BundleIdentity identity{decoded.primary.source, decoded.primary.creationMs, decoded.primary.sequence};
    const auto assembly = reassemblies.find(identity);
    if (assembly != reassemblies.end()) {
        if (assembly->second.destination == decoded.primary.destination && assembly->second.totalLength == decoded.payloadLength &&
            assembly->second.expiry == decoded.expiryMs)
            mergeMaterial(identity, assembly->second, 0, bytes->getBytes().data() + decoded.payloadOffset, decoded.payloadLength);
        else
            ++conflicts;
        return;
    }
    auto wire = bytes->getBytes();
    const auto result = store->admit(std::move(wire), nowMs, std::nullopt, forwardFragments);
    if (result.outcome == BundleStore::Admission::DUPLICATE)
        ++duplicates;
    else if (result.outcome == BundleStore::Admission::CONFLICT)
        ++conflicts;
    else if (result.acceptedIdentity)
        handleAccepted(*result.acceptedIdentity, decoded.primary.destination, nowMs, decoded.ageBlock);
    else
        ++refused;
}

void BundleProtocolAgent::acceptFragment(const std::vector<uint8_t>& wire, const BundleDecodeResult& decoded)
{
    const auto& primary = decoded.primary;
    const auto [offset, total] = *decoded.fragment;
    if (!services.count(primary.destination) || total > maxReassemblyBytes) {
        ++refused;
        return;
    }
    const BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    if (store->containsIdentity(identity)) {
        ++duplicates;
        return;
    }
    auto it = reassemblies.find(identity);
    if (it == reassemblies.end()) {
        if (reassemblies.size() >= maxReassemblies || total > maxReassemblyBytes - reassemblyBytes) {
            ++refused;
            return;
        }
        const auto length = static_cast<size_t>(total);
        it = reassemblies.emplace(identity, Reassembly{primary.destination, decoded.expiryMs, length, 0, false,
                                                      std::vector<uint8_t>(length), std::vector<bool>(length)}).first;
        reassemblyBytes += length;
    }
    auto& assembly = it->second;
    if (assembly.destination != primary.destination || assembly.expiry != decoded.expiryMs || assembly.totalLength != total) {
        ++conflicts;
        return;
    }
    mergeMaterial(identity, assembly, offset, wire.data() + decoded.payloadOffset, decoded.payloadLength);
}

void BundleProtocolAgent::mergeMaterial(const BundleIdentity& identity, Reassembly& assembly, size_t offset,
                                       const uint8_t *payload, size_t length)
{
    if (assembly.delivered) {
        ++duplicates;
        return;
    }
    const auto filledBefore = assembly.filled;
    for (size_t i = 0; i < length; ++i) {
        const size_t index = offset + i;
        // RFC 9171 material extents retain the first bytes received for each range.
        if (!assembly.present[index]) {
            assembly.adu[index] = payload[i];
            assembly.present[index] = true;
            ++assembly.filled;
        }
    }
    if (filledBefore == assembly.filled)
        ++duplicates;
    else if (assembly.filled == assembly.totalLength) {
        const auto& service = services.at(assembly.destination);
        if (service.active)
            deliverReassembly(identity, assembly, service.gateIndex);
    }
}

void BundleProtocolAgent::deliverReassembly(const BundleIdentity& identity, Reassembly& assembly, int gateIndex)
{
    sendDelivery(identity, assembly.destination, assembly.adu.data(), assembly.adu.size(), gateIndex);
    ++reassembledDelivered;
    reassemblyBytes -= assembly.adu.size();
    assembly.delivered = true;
    std::vector<uint8_t>().swap(assembly.adu);
    std::vector<bool>().swap(assembly.present);
}

std::optional<simtime_t> BundleProtocolAgent::admitCreditOffer(const std::vector<uint8_t>& wire, uint16_t credits, simtime_t expires)
{
    Enter_Method_Silent();
    if (!isUp() || credits == 0 || credits > initialCredits || expires <= simTime() || expires.raw() % ticksPerMs != 0)
        return std::nullopt;
    const auto nowMs = getCurrentDtnTime();
    const auto decoded = BundleEncoding::decode(wire, nowMs);
    if (decoded.status != BundleDecodeStatus::ACCEPTED || decoded.ageBlock ||
        isUnknownLocalService(decoded.primary.destination) || (services.count(decoded.primary.destination) && credits != 1))
        return std::nullopt;
    const auto effectiveExpiry = std::min(decoded.expiryMs, epochOffsetMs + expires.raw() / ticksPerMs);
    if (!isRepresentableExpiry(effectiveExpiry))
        return std::nullopt;
    purgeExpired(nowMs);
    const auto result = store->admit(std::vector<uint8_t>(wire), nowMs, effectiveExpiry);
    if (!result.acceptedIdentity) {
        scheduleExpiry();
        return std::nullopt;
    }
    const auto creditExpiry = SimTime::fromRaw((effectiveExpiry - epochOffsetMs) * ticksPerMs);
    handleAccepted(*result.acceptedIdentity, decoded.primary.destination, nowMs, std::nullopt, credits, creditExpiry);
    scheduleExpiry();
    notifyForwardingChange();
    return creditExpiry;
}

void BundleProtocolAgent::debitCredits(const BundleIdentity& identity, uint16_t credits)
{
    Enter_Method_Silent();
    auto& record = forwardingRecords.at(identity);
    if (credits == 0 || credits > record.credits)
        throw cRuntimeError("Invalid bundle credit debit");
    record.credits -= credits;
}

void BundleProtocolAgent::handleAccepted(const BundleIdentity& identity, const std::string& destination, uint64_t nowMs,
                                        std::optional<BundleDecodeResult::AgeBlock> age, uint16_t credits, simtime_t creditExpiry)
{
    ++accepted;
    peakStoredBytes = std::max(peakStoredBytes, store->getByteCount());
    const auto service = services.find(destination);
    if (service == services.end()) {
        forwardingRecords.emplace(identity, ForwardingRecord{destination, simTime(), age, credits, creditExpiry});
        return;
    }
    if (service->second.active)
        deliver(identity, service->second.gateIndex, nowMs);
    else
        pendingLocalDelivery.emplace(identity, destination);
}

void BundleProtocolAgent::deliver(const BundleIdentity& identity, int gateIndex, uint64_t nowMs)
{
    const auto wire = store->release(identity, nowMs);
    if (!wire)
        throw cRuntimeError("Pending bundle is no longer in storage");
    const auto decoded = BundleEncoding::decode(*wire, nowMs);
    ASSERT(decoded.status == BundleDecodeStatus::ACCEPTED);
    sendDelivery(identity, decoded.primary.destination, wire->data() + decoded.payloadOffset, decoded.payloadLength, gateIndex);
}

void BundleProtocolAgent::sendDelivery(const BundleIdentity& identity, const std::string& destination,
                                       const uint8_t *adu, size_t length, int gateIndex)
{
    auto delivery = new BundleDelivery("bundle delivery");
    delivery->setSource(identity.source.c_str());
    delivery->setDestination(destination.c_str());
    delivery->setCreationMs(identity.creationMs);
    delivery->setSequence(identity.sequence);
    delivery->setAduArraySize(length);
    for (size_t i = 0; i < length; ++i)
        delivery->setAdu(i, adu[i]);
    ++delivered;
    send(delivery, "consumerOut", gateIndex);
}

void BundleProtocolAgent::handleMessageWhenUp(cMessage *msg)
{
    const auto nowMs = getCurrentDtnTime();
    purgeExpired(nowMs);
    if (msg != expiryTimer) {
        const std::unique_ptr<cMessage> owner(msg);
        if (msg->arrivedOn("producerIn"))
            handleRequest(*check_and_cast<BundleRequest *>(msg), nowMs);
        else if (msg->arrivedOn("registrationIn"))
            handleRegistration(*check_and_cast<BundleRegistration *>(msg), nowMs);
        else if (msg->arrivedOn("bundleIn"))
            handleIncoming(*check_and_cast<Packet *>(msg), nowMs);
        else
            throw cRuntimeError("Unexpected bundle agent message");
    }
    scheduleExpiry();
    notifyForwardingChange();
}

void BundleProtocolAgent::handleMessageWhenDown(cMessage *msg)
{
    if (msg->arrivedOn("producerIn")) {
        const std::unique_ptr<cMessage> owner(msg);
        sendResult(*check_and_cast<BundleRequest *>(msg), BUNDLE_DOWN);
    }
    else if (msg->arrivedOn("bundleIn")) {
        ++refused;
        delete msg;
    }
    else
        ApplicationBase::handleMessageWhenDown(msg);
}

void BundleProtocolAgent::handleStartOperation(LifecycleOperation *)
{
    if (initialCredits && creditAgentStarted)
        throw cRuntimeError("Spray-and-Wait agent has volatile credits and cannot restart");
    creditAgentStarted = true;
}

void BundleProtocolAgent::handleStopOperation(LifecycleOperation *)
{
    clearVolatileState();
}

void BundleProtocolAgent::handleCrashOperation(LifecycleOperation *)
{
    clearVolatileState();
}

void BundleProtocolAgent::finish()
{
    recordScalar("accepted", accepted);
    recordScalar("refused", refused);
    recordScalar("duplicates", duplicates);
    recordScalar("conflicts", conflicts);
    recordScalar("delivered", delivered);
    recordScalar("expired", expired);
    recordScalar("expiredBytes", expiredBytes);
    recordScalar("peakStoredBytes", peakStoredBytes);
    recordScalar("stoppedDiscards", stoppedDiscards);
    recordScalar("storedRecords", store->getRecordCount());
    recordScalar("storedBytes", store->getByteCount());
    recordScalar("tombstones", store->getTombstoneCount());
    recordScalar("udpSubmitted", udpSubmitted);
    recordScalar("udpRefused", udpRefused);
    if (maxReassemblyBytes)
        recordScalar("reassembledDelivered", reassembledDelivered);
    ASSERT(accepted + reassembledDelivered == delivered + expired + stoppedDiscards + store->getRecordCount());
}

} // namespace inet::dtn
