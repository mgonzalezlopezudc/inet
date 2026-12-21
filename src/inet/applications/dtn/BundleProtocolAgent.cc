//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/dtn/BundleProtocolAgent.h"
#include "inet/applications/dtn/BundleUdpCla.h"
#include "inet/applications/dtn/BundleContactRouting.h"
#include "inet/applications/dtn/IBundleSecurity.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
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
        const auto reassemblyReportLimit = par("maxReassemblyReportSubjects").intValue();
        const auto hopLimitReportLimit = par("maxHopLimitReportSubjects").intValue();
        const auto fragmentPayload = par("fragmentPayloadBytes").intValue();
        const auto refragmentPayload = par("refragmentPayloadBytes").intValue();
        if (!configuredSource || offset <= 0 ||
            maxRecords <= 0 || maxTombstones <= 0 || maxStoredBytes <= 0 || reassemblyBudget < 0 ||
            (reassemblyBudget > 0 && reassemblyLimit <= 0) || reassemblyReportLimit < 0 || hopLimitReportLimit < 0 || fragmentPayload < 0 ||
            fragmentPayload > static_cast<int64_t>(BundleEncoding::MAX_BUNDLE_BYTES) || refragmentPayload < 0 ||
            refragmentPayload > static_cast<int64_t>(BundleEncoding::MAX_BUNDLE_BYTES))
            throw cRuntimeError("Invalid bundle agent configuration");
        maxReassemblyBytes = reassemblyBudget;
        maxReassemblyReportSubjects = reassemblyReportLimit;
        maxHopLimitReportSubjects = hopLimitReportLimit;
        if (maxReassemblyBytes)
            maxReassemblies = reassemblyLimit;
        fragmentPayloadBytes = fragmentPayload;
        forwardFragments = par("forwardFragments");
        forwardHopCount = par("forwardHopCount");
        attachPreviousNode = par("attachPreviousNode");
        refragmentPayloadBytes = refragmentPayload;
        if (refragmentPayloadBytes && !forwardFragments)
            throw cRuntimeError("Refragmentation requires fragment forwarding");
        sourceEid = *configuredSource;
        const char *securityPath = par("securityModule").stringValue();
        if (*securityPath)
            security = check_and_cast<IBundleSecurity *>(getModuleByPath(securityPath));
        enableDeliveryReports = par("enableDeliveryReports");
        retireDeliveredBundles = par("retireDeliveredBundles");
        if (retireDeliveredBundles && !enableDeliveryReports)
            throw cRuntimeError("Retiring delivered bundles requires delivery reports");
        enableReceptionReports = par("enableReceptionReports");
        enableForwardingReports = par("enableForwardingReports");
        enableDeletionReports = par("enableDeletionReports");
        const auto reportLifetime = par("deliveryReportLifetimeMs").intValue();
        if (statusReportsEnabled() && (reportLifetime < 1 || !BundleEncoding::normalizeAdministrativeEndpoint(sourceEid)))
            throw cRuntimeError("Status reports require an administrative endpoint and a positive lifetime");
        deliveryReportLifetimeMs = statusReportsEnabled() ? reportLifetime : 0;
        if (SimTime::getScaleExp() > -3)
            throw cRuntimeError("Simulation resolution cannot represent one millisecond");
        epochOffsetMs = offset;
        ticksPerMs = SimTime(1, SIMTIME_MS).raw();
        if (epochOffsetMs > std::numeric_limits<uint64_t>::max() - SimTime::getMaxTime().raw() / ticksPerMs)
            throw cRuntimeError("DTN epoch exceeds the time domain");
        store.emplace(maxRecords, maxTombstones, maxStoredBytes);
        persistentStore = par("persistentStore");
        bool exporting = *par("exportQueueFile").stringValue();
        bool importing = *par("importQueueFile").stringValue();
        if ((exporting || importing) && (!persistentStore || exporting == importing))
            throw cRuntimeError("Queue transfer requires persistentStore and exactly one import or export file");
        udpCla = getConfiguredUdpCla();
        if (udpCla) {
            const auto copies = udpCla->getConfiguredSprayCopies();
            if (copies < 0 || copies > UINT16_MAX || (copies != 0 && SimTime::getScaleExp() != -9))
                throw cRuntimeError("Spray-and-Wait requires a 16-bit credit budget and nanosecond simulation ticks");
            initialCredits = copies;
            if (initialCredits && (fragmentPayloadBytes || forwardFragments || statusReportsEnabled()))
                throw cRuntimeError("Spray-and-Wait requires whole bundles without status reports");
        }
        if (persistentStore && initialCredits)
            throw cRuntimeError("Persistent bundle storage cannot restore volatile Spray-and-Wait credits");
        if (forwardHopCount && (security || initialCredits || (udpCla && udpCla->isBlindReplicationConfigured())))
            throw cRuntimeError("Hop Count forwarding requires unprotected bundles and static routes");
        if (attachPreviousNode && (security || initialCredits || (udpCla && udpCla->isBlindReplicationConfigured()) ||
                                   !BundleEncoding::normalizeAdministrativeEndpoint(sourceEid)))
            throw cRuntimeError("Previous Node attachment requires a node ID, unprotected bundles and static routes");
        bpsecWaypoint = par("bpsecWaypoint");
        acceptBpsecWaypointHopCount = par("acceptBpsecWaypointHopCount");
        const auto residenceLimit = par("maxDataBundleResidence").intValue();
        if (residenceLimit < 0 ||
            (residenceLimit && (security || bpsecWaypoint || acceptBpsecWaypointHopCount || initialCredits ||
                                fragmentPayloadBytes || forwardFragments || maxReassemblyBytes)))
            throw cRuntimeError("A data bundle residence cap requires unprotected whole bundles without credit transfers");
        maxDataBundleResidenceMs = residenceLimit;
        deleteOnNoKnownRoute = par("deleteOnNoKnownRoute");
        deleteOnNoTimelyContact = par("deleteOnNoTimelyContact");
        if ((deleteOnNoKnownRoute || deleteOnNoTimelyContact) &&
            (!udpCla || gate("bundleIn")->getPathStartGate() != udpCla->gate("bundleOut") ||
             security || bpsecWaypoint || acceptBpsecWaypointHopCount || initialCredits ||
             udpCla->isBlindReplicationConfigured() || fragmentPayloadBytes || forwardFragments || maxReassemblyBytes))
            throw cRuntimeError("Routing deletion requires the owning static UDP layer and unprotected whole bundles");
        if ((bpsecWaypoint || acceptBpsecWaypointHopCount) &&
            (!udpCla || gate("bundleIn")->getPathStartGate() != udpCla->gate("bundleOut") ||
             initialCredits || udpCla->isBlindReplicationConfigured()))
            throw cRuntimeError("The BPSec waypoint profile requires the owning static UDP convergence layer");
        if (bpsecWaypoint) {
            const auto source = BundleEncoding::normalizeAdministrativeEndpoint(par("bpsecWaypointSource").stringValue());
            const auto destination = BundleEncoding::normalizeEndpoint(par("bpsecWaypointDestination").stringValue(), false);
            const auto residence = par("bpsecWaypointMaxResidence").intValue();
            if (acceptBpsecWaypointHopCount || security || statusReportsEnabled() || attachPreviousNode ||
                fragmentPayloadBytes || forwardFragments || maxReassemblyBytes || !source || !destination ||
                !BundleEncoding::normalizeAdministrativeEndpoint(sourceEid) ||
                BundleEncoding::isSameNode(*source, sourceEid) || BundleEncoding::isSameNode(*destination, sourceEid) ||
                BundleEncoding::isSameNode(*source, *destination) || residence <= 0 ||
                gateSize("producerIn") || gateSize("registrationIn"))
                throw cRuntimeError("Invalid dedicated BPSec waypoint configuration");
            bpsecWaypointSource = *source;
            bpsecWaypointDestination = *destination;
            bpsecWaypointMaxResidence = residence;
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

BundleUdpCla *BundleProtocolAgent::getConfiguredUdpCla() const
{
    const char *path = par("udpClaModule").stringValue();
    return *path ? check_and_cast<BundleUdpCla *>(getModuleByPath(path)) : nullptr;
}

bool BundleProtocolAgent::isScheduledUdpRoutingConfigured() const
{
    const auto adapter = getConfiguredUdpCla();
    return adapter && adapter->isScheduledRoutingConfigured();
}

bool BundleProtocolAgent::supportsScheduledUdpRouting() const
{
    return !deleteOnNoKnownRoute && !deleteOnNoTimelyContact && !maxDataBundleResidenceMs &&
           !attachPreviousNode && !forwardHopCount && !forwardFragments && !bpsecWaypoint &&
           !acceptBpsecWaypointHopCount && !security && !fragmentPayloadBytes &&
           !refragmentPayloadBytes && !maxReassemblyBytes;
}

std::optional<BundleProtocolAgent::ScheduledSnapshot> BundleProtocolAgent::getScheduledSnapshot(const BundleIdentity& identity) const
{
    Enter_Method_Silent();
    if (!store || storeOffline)
        return std::nullopt;
    const auto record = forwardingRecords.find(identity);
    if (record == forwardingRecords.end() || record->second.udpAttempted)
        return std::nullopt;
    const auto entry = store->entries.find(identity);
    if (entry == store->entries.end() || !entry->second.wire || entry->second.expiryMs <= getCurrentDtnTime())
        return std::nullopt;
    const auto decoded = BundleEncoding::decode(*entry->second.wire, getCurrentDtnTime());
    if (!BundleContactRouting::eligible(decoded, record->second.ageBlock || record->second.hopCountBlock ||
                                                record->second.previousNodeRewrite))
        return std::nullopt;
    const auto expiry = BundleContactRouting::deadline(entry->second.expiryMs, epochOffsetMs, ticksPerMs);
    const auto destination = BundleContactRouting::nodeForEndpoint(decoded.primary.destination);
    if (!expiry || !destination)
        return std::nullopt;
    return ScheduledSnapshot{entry->second.wire->size(), *destination, *expiry};
}

bool BundleProtocolAgent::isUnknownLocalService(const std::string& destination) const
{
    return BundleEncoding::isSameNode(destination, sourceEid) && services.find(destination) == services.end();
}

bool BundleProtocolAgent::supportsHopCount(const BundleDecodeResult& decoded) const
{
    if (!decoded.hopCountBlock)
        return true;
    const auto& hop = *decoded.hopCountBlock;
    if (services.count(decoded.primary.destination))
        return hop.count <= hop.limit;
    return forwardHopCount && !decoded.primary.administrative && hop.count < hop.limit;
}

bool BundleProtocolAgent::acceptsDestination(const BundleDecodeResult& decoded) const
{
    const auto& primary = decoded.primary;
    if (primary.administrative && BundleEncoding::isSameNode(primary.destination, sourceEid))
        return primary.destination == sourceEid && decoded.statusReport &&
               reportEnabled(decoded.statusReport->assertion) &&
               BundleEncoding::isSameNode(decoded.statusReport->subjectSource, sourceEid);
    return !isUnknownLocalService(primary.destination);
}

bool BundleProtocolAgent::statusReportsEnabled() const
{
    return enableDeliveryReports || enableReceptionReports || enableForwardingReports || enableDeletionReports;
}

bool BundleProtocolAgent::reportEnabled(BundleStatusAssertion assertion) const
{
    switch (assertion) {
        case BundleStatusAssertion::RECEPTION: return enableReceptionReports;
        case BundleStatusAssertion::FORWARDING: return enableForwardingReports;
        case BundleStatusAssertion::DELIVERY: return enableDeliveryReports;
        case BundleStatusAssertion::DELETION: return enableDeletionReports;
    }
    return false;
}

void BundleProtocolAgent::purgeExpired(uint64_t nowMs, bool reportDeletions)
{
    for (auto entry = hopLimitReportSubjects.begin(); entry != hopLimitReportSubjects.end();) {
        if (entry->second <= nowMs)
            entry = hopLimitReportSubjects.erase(entry);
        else
            ++entry;
    }
    std::vector<BundleStore::ExpiredReportSubject> reportSubjects;
    for (auto entry = reassemblies.begin(); entry != reassemblies.end();) {
        if (entry->second.expiry <= nowMs) {
            reassemblyBytes -= entry->second.adu.size();
            reassemblyReportSubjects -= entry->second.expiryReports.size();
            if (reportDeletions)
                for (auto& subject : entry->second.expiryReports)
                    reportSubjects.push_back(std::move(subject));
            entry = reassemblies.erase(entry);
        }
        else
            ++entry;
    }
    if (auto next = store->getNextExpiry(); next && *next <= nowMs) {
        const auto bytesBefore = store->getByteCount();
        expired += store->expire(nowMs, enableDeletionReports && reportDeletions ? &reportSubjects : nullptr);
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
    for (const auto& subject : reportSubjects)
        generateStatusReport(subject.primary, BundleStatusAssertion::DELETION, nowMs, subject.fragmentExtent, subject.reason);
}

void BundleProtocolAgent::scheduleExpiry()
{
    auto next = store->getNextExpiry();
    for (const auto& entry : reassemblies)
        if (!next || entry.second.expiry < *next)
            next = entry.second.expiry;
    for (const auto& entry : hopLimitReportSubjects)
        if (!next || entry.second < *next)
            next = entry.second;
    if (!next) {
        cancelEvent(expiryTimer);
        return;
    }
    const auto expiryValue = BundleContactRouting::deadline(*next, epochOffsetMs, ticksPerMs);
    if (!expiryValue)
        throw cRuntimeError("Bundle expiry is outside the simulation time domain");
    const auto expiry = *expiryValue;
    if (!expiryTimer->isScheduled() || expiryTimer->getArrivalTime() != expiry)
        rescheduleAt(expiry, expiryTimer);
}

void BundleProtocolAgent::exportQueue(const char *path) const
{
    // The contact scheduler keeps submission markers outside the bundle store.
    // Ordinary UDP forwarding need not set the per-record routing attempt flag.
    if (udpSubmitted)
        throw cRuntimeError("Queue export requires unsent locally originated whole bundles");
    if (store->entries.size() != forwardingRecords.size() || !reassemblies.empty() || !hopLimitReportSubjects.empty())
        throw cRuntimeError("Queue export cannot discard local delivery, reassembly or duplicate history");
    for (const auto& [identity, record] : forwardingRecords)
        if (identity.source != sourceEid || identity.fragmentExtent || record.udpAttempted || record.forwardingReported ||
            record.ageBlock || record.hopCountBlock || record.previousNodeRewrite || record.routingDeletionExpiry ||
            identity.creationMs != epochOffsetMs + record.admissionTime.raw() / ticksPerMs)
            throw cRuntimeError("Queue export requires unsent locally originated whole bundles");

    std::string temporary = std::string(path) + ".tmp";
    std::ofstream output(temporary, std::ios::binary);
    output << "INET-BP7-1 " << sourceEid << ' ' << epochOffsetMs << ' ' << ticksPerMs << ' '
           << maxDataBundleResidenceMs << ' ' << simTime().raw() << ' ' << forwardingRecords.size() << '\n';
    for (const auto& [identity, record] : forwardingRecords) {
        const auto& wire = *store->entries.at(identity).wire;
        output << record.admissionTime.raw() << ' ' << wire.size() << '\n';
        output.write(reinterpret_cast<const char *>(wire.data()), wire.size());
    }
    output.close();
    if (!output || std::rename(temporary.c_str(), path))
        throw cRuntimeError("Cannot publish bundle queue '%s'", path);
}

void BundleProtocolAgent::importQueue(const char *path)
{
    if (accepted || lastCreationMs || !store->entries.empty() || !reassemblies.empty() || !hopLimitReportSubjects.empty())
        throw cRuntimeError("Queue import requires an unused agent");
    std::ifstream input(path, std::ios::binary);
    std::string version, source;
    uint64_t epoch, scale, residence;
    int64_t saved;
    size_t count;
    if (!(input >> version >> source >> epoch >> scale >> residence >> saved >> count) || input.get() != '\n' ||
        version != "INET-BP7-1" || source != sourceEid || epoch != epochOffsetMs || scale != ticksPerMs ||
        residence != maxDataBundleResidenceMs || saved < 0 || saved / ticksPerMs >= simTime().raw() / ticksPerMs ||
        count > store->maxRecords)
        throw cRuntimeError("Missing or incompatible bundle queue '%s'", path);
    // Validate the entire file before exposing records to a contact. Replaying admission
    // at its original time preserves both the residence cap and the absolute lifetime.
    BundleStore staged(store->maxRecords, store->maxTombstones, store->maxBytes);
    std::map<BundleIdentity, ForwardingRecord> records;
    for (size_t i = 0; i < count; ++i) {
        int64_t admission;
        size_t length;
        if (!(input >> admission >> length) || input.get() != '\n' || admission < 0 || admission > saved ||
            !length || length > BundleEncoding::MAX_BUNDLE_BYTES || !staged.hasCapacity(length))
            throw cRuntimeError("Invalid bundle queue entry %zu", i);
        std::vector<uint8_t> wire(length);
        if (!input.read(reinterpret_cast<char *>(wire.data()), length))
            throw cRuntimeError("Truncated bundle queue entry %zu", i);
        auto nowMs = epochOffsetMs + admission / ticksPerMs;
        auto decoded = BundleEncoding::decode(wire, nowMs);
        if (decoded.status != BundleDecodeStatus::ACCEPTED || decoded.primary.source != sourceEid ||
            decoded.primary.creationMs != nowMs || decoded.primary.administrative || decoded.primary.requestsStatusReport() ||
            decoded.ageBlock || decoded.hopCountBlock || decoded.previousNodeBlock || !isRepresentableExpiry(decoded.expiryMs) ||
            BundleEncoding::isSameNode(decoded.primary.destination, sourceEid))
            throw cRuntimeError("Invalid queued bundle %zu", i);
        auto expiry = maxDataBundleResidenceMs ? nowMs + std::min(maxDataBundleResidenceMs, decoded.expiryMs - nowMs) : decoded.expiryMs;
        auto result = staged.admitDecoded(std::move(wire), decoded, nowMs, expiry, maxDataBundleResidenceMs != 0);
        if (!result.acceptedIdentity || expiry <= epochOffsetMs + saved / ticksPerMs)
            throw cRuntimeError("Duplicate or stale bundle queue entry %zu", i);
        records.emplace(*result.acceptedIdentity, ForwardingRecord{decoded.primary.destination, SimTime::fromRaw(admission)});
    }
    if (input.peek() != std::char_traits<char>::eof() || input.bad())
        throw cRuntimeError("Invalid bundle queue trailer");
    store = std::move(staged);
    forwardingRecords = std::move(records);
    accepted += count;
    peakStoredBytes = store->getByteCount();
}

void BundleProtocolAgent::clearVolatileState()
{
    purgeExpired(getCurrentDtnTime(), false);
    if (!storeRestarts && *par("exportQueueFile").stringValue())
        exportQueue(par("exportQueueFile").stringValue());
    // Keep absolute deadlines, admission times and forwarding history together.
    // The local service registrations and expiry event are always volatile.
    if (persistentStore)
        storeOffline = true;
    else {
        stoppedDiscards += store->getRecordCount();
        store->clear();
        pendingLocalDelivery.clear();
        forwardingRecords.clear();
        reassemblies.clear();
        hopLimitReportSubjects.clear();
        reassemblyBytes = 0;
        reassemblyReportSubjects = 0;
    }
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
    if (storeOffline) {
        static const std::map<BundleIdentity, ForwardingRecord> empty;
        return empty;
    }
    if (isUp()) {
        purgeExpired(getCurrentDtnTime());
        scheduleExpiry();
    }
    return forwardingRecords;
}

std::optional<simtime_t> BundleProtocolAgent::getForwardingExpiry(const BundleIdentity& identity) const
{
    Enter_Method_Silent();
    if (!store || storeOffline)
        return std::nullopt;
    const auto entry = store->entries.find(identity);
    if (entry == store->entries.end() || !entry->second.wire)
        return std::nullopt;
    return BundleContactRouting::deadline(entry->second.expiryMs, epochOffsetMs, ticksPerMs);
}

bool BundleProtocolAgent::deletesOnRoutingFailure(BundleStatusReason reason) const
{
    return (reason == BundleStatusReason::NO_KNOWN_ROUTE && deleteOnNoKnownRoute) ||
           (reason == BundleStatusReason::NO_TIMELY_CONTACT && deleteOnNoTimelyContact);
}

void BundleProtocolAgent::deleteRoutingFailure(const BundleIdentity& identity, BundleStatusReason reason)
{
    Enter_Method_Silent();
    const auto record = forwardingRecords.find(identity);
    if (!deletesOnRoutingFailure(reason) || record == forwardingRecords.end() || !record->second.routingDeletionExpiry)
        throw cRuntimeError("Invalid terminal bundle routing disposition");
    const auto nowMs = getCurrentDtnTime();
    const auto wire = store->release(identity, nowMs, BundleStore::ReleaseDisposition::ROUTING_DELETED);
    if (!wire)
        throw cRuntimeError("A terminal bundle is missing from the store");
    forwardingRecords.erase(record);
    ++(reason == BundleStatusReason::NO_KNOWN_ROUTE ? deletedNoKnownRoute : deletedNoTimelyContact);
    if (enableDeletionReports) {
        const auto subject = BundleEncoding::decode(*wire, nowMs);
        ASSERT(subject.status == BundleDecodeStatus::ACCEPTED && !subject.primary.administrative);
        if (subject.primary.requestDeletionReport)
            generateStatusReport(subject.primary, BundleStatusAssertion::DELETION, nowMs, std::nullopt, reason);
    }
    scheduleExpiry();
}

Ptr<const BytesChunk> BundleProtocolAgent::prepareForwardingData(const BundleIdentity& identity) const
{
    Enter_Method_Silent();
    if (storeOffline)
        return nullptr;
    const auto wire = store->findWire(identity);
    if (!wire)
        throw cRuntimeError("A forwarding bundle is missing from the store");
    if (security) {
        const auto protectedWire = BundleEncoding::protect(*wire, getCurrentDtnTime(), *security);
        return protectedWire ? makeShared<BytesChunk>(*protectedWire) : nullptr;
    }
    const auto& record = forwardingRecords.at(identity);
    if (!record.ageBlock && !record.hopCountBlock && !record.previousNodeRewrite)
        return makeShared<BytesChunk>(*wire);
    const auto admittedAt = epochOffsetMs + record.admissionTime.raw() / ticksPerMs;
    const auto updated = BundleEncoding::advanceForwardingExtensions(
        *wire, record.ageBlock, getCurrentDtnTime() - admittedAt, record.hopCountBlock, record.previousNodeRewrite);
    return updated ? makeShared<BytesChunk>(*updated) : nullptr;
}

void BundleProtocolAgent::markUdpAttempt(const BundleIdentity& identity)
{
    Enter_Method_Silent();
    forwardingRecords.at(identity).udpAttempted = true;
}

size_t BundleProtocolAgent::countUdpAttemptedRecords() const
{
    Enter_Method_Silent();
    // At finish, count retained markers even offline. getForwardingRecords() can hide or expire them.
    return std::count_if(forwardingRecords.begin(), forwardingRecords.end(), [](const auto& entry) {
        return entry.second.udpAttempted;
    });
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
    BundlePrimaryBlock primary{*destination, sourceEid, nowMs, sequence, request.getLifetimeMs()};
    primary.requestDeliveryReport = request.getRequestDeliveryReport() || retireDeliveredBundles;
    primary.requestReceptionReport = request.getRequestReceptionReport();
    primary.requestForwardingReport = request.getRequestForwardingReport();
    primary.requestDeletionReport = request.getRequestDeletionReport();
    if (security && (!BundleEncoding::isSameNode(primary.destination, security->getPeerNode()) ||
        primary.requestsStatusReport() || request.getReportStatusTime())) {
        sendResult(request, BUNDLE_UNSUPPORTED);
        return;
    }
    if (primary.requestsStatusReport()) {
        if ((primary.requestDeliveryReport && !enableDeliveryReports) ||
            (primary.requestReceptionReport && !enableReceptionReports) ||
            (primary.requestForwardingReport && !enableForwardingReports) ||
            (primary.requestDeletionReport && !enableDeletionReports)) {
            sendResult(request, BUNDLE_UNSUPPORTED);
            return;
        }
        primary.reportTo = sourceEid;
        primary.reportStatusTime = request.getReportStatusTime();
    }
    else if (request.getReportStatusTime()) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    if (primary.lifetimeMs >= UINT64_MAX - primary.creationMs ||
        !isRepresentableExpiry(primary.creationMs + primary.lifetimeMs + 1)) {
        sendResult(request, BUNDLE_INVALID);
        return;
    }
    const size_t length = request.getAduArraySize();
    if (fragmentPayloadBytes && length > fragmentPayloadBytes && !services.count(primary.destination)) {
        if (primary.requestDeliveryReport)
            sendResult(request, BUNDLE_UNSUPPORTED);
        else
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
    auto wire = BundleEncoding::encode(primary, adu);
    const auto result = maxDataBundleResidenceMs ?
        admitWithResidenceLimit(std::move(wire), BundleEncoding::decode(wire, nowMs), nowMs) :
        store->admit(std::move(wire), nowMs);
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
    auto wire = std::vector<uint8_t>(bytes->getBytes());
    if (bpsecWaypoint)
        admitWaypointBundle(std::move(wire), nowMs);
    else
        admitIncomingWire(std::move(wire), nowMs, true);
}

void BundleProtocolAgent::admitWaypointBundle(std::vector<uint8_t>&& wire, uint64_t nowMs)
{
    const auto decoded = BundleEncoding::decodeProtectedWaypoint(wire, nowMs);
    if (decoded.status != BundleDecodeStatus::ACCEPTED || !decoded.hopCountBlock ||
        decoded.hopCountBlock->count >= decoded.hopCountBlock->limit ||
        decoded.primary.source != bpsecWaypointSource || decoded.primary.destination != bpsecWaypointDestination) {
        ++refused;
        return;
    }
    const auto expiry = nowMs + std::min(bpsecWaypointMaxResidence, decoded.expiryMs - nowMs);
    if (!isRepresentableExpiry(expiry)) {
        ++refused;
        return;
    }
    const auto result = store->admitDecoded(std::move(wire), decoded, nowMs, expiry);
    if (result.outcome == BundleStore::Admission::DUPLICATE)
        ++duplicates;
    else if (result.outcome == BundleStore::Admission::CONFLICT)
        ++conflicts;
    else if (result.acceptedIdentity)
        handleAccepted(*result.acceptedIdentity, decoded.primary.destination, nowMs, std::nullopt, 0,
                       SIMTIME_ZERO, decoded.hopCountBlock);
    else
        ++refused;
}

BundleStore::Admission BundleProtocolAgent::admitIncomingWire(std::vector<uint8_t>&& wire, uint64_t nowMs, bool allowFragments)
{
    auto incoming = security ? BundleEncoding::openProtected(wire, nowMs, *security, acceptBpsecWaypointHopCount)
                             : std::optional(std::move(wire));
    if (!incoming) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    const bool supportFragments = allowFragments && (maxReassemblyBytes || forwardFragments);
    const auto decoded = BundleEncoding::decode(*incoming, nowMs, BundleEncoding::MAX_BUNDLE_BYTES,
                                               supportFragments);
    if (decoded.status != BundleDecodeStatus::ACCEPTED || !isRepresentableExpiry(decoded.expiryMs) ||
        !acceptsDestination(decoded) ||
        (decoded.previousNodeBlock && !services.count(decoded.primary.destination) &&
         udpCla && udpCla->isBlindReplicationConfigured())) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    if (!supportsHopCount(decoded)) {
        ++refused;
        const auto& hop = *decoded.hopCountBlock;
        if (hop.count > hop.limit && !decoded.primary.administrative &&
            (forwardHopCount || services.count(decoded.primary.destination)))
            reportHopLimitExceeded(decoded, nowMs);
        return BundleStore::Admission::INVALID;
    }
    if (!decoded.fragment)
        return storeIncomingBundle(std::move(*incoming), decoded, nowMs);

    BundleStore::Admission admission;
    if (services.count(decoded.primary.destination))
        admission = acceptFragment(*incoming, decoded);
    else if (!forwardFragments) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    else if (refragmentPayloadBytes && decoded.payloadLength > refragmentPayloadBytes)
        admission = acceptRefragmented(*incoming, decoded, nowMs);
    else
        admission = storeIncomingBundle(std::move(*incoming), decoded, nowMs);
    if (admission == BundleStore::Admission::ACCEPTED && enableReceptionReports && decoded.primary.requestReceptionReport)
        generateStatusReport(decoded.primary, BundleStatusAssertion::RECEPTION, nowMs,
                             BundleFragmentExtent{decoded.fragment->offset, decoded.payloadLength});
    return admission;
}

BundleStore::Admission BundleProtocolAgent::storeIncomingBundle(std::vector<uint8_t>&& wire, const BundleDecodeResult& decoded,
                                                               uint64_t nowMs)
{
    const BundleIdentity identity{decoded.primary.source, decoded.primary.creationMs, decoded.primary.sequence};
    const auto assembly = reassemblies.find(identity);
    if (assembly != reassemblies.end()) {
        if (assembly->second.destination == decoded.primary.destination && assembly->second.totalLength == decoded.payloadLength &&
            assembly->second.expiry == decoded.expiryMs) {
            return mergeMaterial(identity, assembly->second, 0, wire.data() + decoded.payloadOffset, decoded.payloadLength);
        }
        ++conflicts;
        return BundleStore::Admission::CONFLICT;
    }
    const auto result = maxDataBundleResidenceMs && !decoded.primary.administrative ?
        admitWithResidenceLimit(std::move(wire), decoded, nowMs) :
        store->admit(std::move(wire), nowMs, std::nullopt, forwardFragments);
    if (result.outcome == BundleStore::Admission::DUPLICATE)
        ++duplicates;
    else if (result.outcome == BundleStore::Admission::ROUTING_DELETED)
        ++routingDeletionReplays;
    else if (result.outcome == BundleStore::Admission::TRAFFIC_PARED)
        ++trafficParedReplays;
    else if (result.outcome == BundleStore::Admission::CONFLICT)
        ++conflicts;
    else if (result.acceptedIdentity) {
        if (decoded.statusReport && decoded.primary.destination == sourceEid) {
            ++accepted;
            receiveStatusReport(*result.acceptedIdentity, nowMs);
        }
        else {
            if (!decoded.fragment && enableReceptionReports && decoded.primary.requestReceptionReport)
                generateStatusReport(decoded.primary, BundleStatusAssertion::RECEPTION, nowMs);
            auto previousNodeRewrite = decoded.previousNodeBlock;
            const bool attach = attachPreviousNode && !decoded.primary.administrative && !decoded.fragment &&
                !BundleEncoding::isSameNode(decoded.primary.source, sourceEid) && !services.count(decoded.primary.destination);
            if (previousNodeRewrite)
                previousNodeRewrite->nodeEid = attach ? sourceEid : std::string{};
            else if (attach)
                previousNodeRewrite = BundleDecodeResult::PreviousNodeBlock{
                    sourceEid, decoded.firstUnusedBlockNumber, decoded.primaryEnd, decoded.primaryEnd};
            handleAccepted(*result.acceptedIdentity, decoded.primary.destination, nowMs, decoded.ageBlock,
                           0, SIMTIME_ZERO, decoded.hopCountBlock, std::move(previousNodeRewrite), decoded.primary.administrative);
        }
    }
    else
        ++refused;
    return result.outcome;
}

BundleStore::AdmissionResult BundleProtocolAgent::admitWithResidenceLimit(std::vector<uint8_t>&& wire,
                                                                        const BundleDecodeResult& decoded, uint64_t nowMs)
{
    ASSERT(decoded.status == BundleDecodeStatus::ACCEPTED && decoded.expiryMs > nowMs);
    const auto expiry = nowMs + std::min(maxDataBundleResidenceMs, decoded.expiryMs - nowMs);
    return store->admitDecoded(std::move(wire), decoded, nowMs, expiry, true);
}

BundleStore::Admission BundleProtocolAgent::admitTcpBundle(std::vector<uint8_t>&& wire, bool allowFragments)
{
    Enter_Method_Silent();
    if (!isUp() || initialCredits || bpsecWaypoint || acceptBpsecWaypointHopCount)
        return BundleStore::Admission::INVALID;
    const auto nowMs = getCurrentDtnTime();
    purgeExpired(nowMs);
    const auto admission = admitIncomingWire(std::move(wire), nowMs, allowFragments);
    scheduleExpiry();
    notifyForwardingChange();
    return admission;
}

void BundleProtocolAgent::recordTcpForwarding(const BundleIdentity& identity)
{
    Enter_Method_Silent();
    if (!enableForwardingReports || !isUp())
        return;
    const auto nowMs = getCurrentDtnTime();
    purgeExpired(nowMs);
    const auto record = forwardingRecords.find(identity);
    if (record != forwardingRecords.end() && !record->second.forwardingReported) {
        const auto wire = store->findWire(identity);
        ASSERT(wire != nullptr);
        const auto decoded = BundleEncoding::decode(*wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, identity.fragmentExtent.has_value());
        if (decoded.status == BundleDecodeStatus::ACCEPTED && decoded.primary.requestForwardingReport) {
            record->second.forwardingReported = true;
            generateStatusReport(decoded.primary, BundleStatusAssertion::FORWARDING, nowMs, identity.fragmentExtent);
        }
    }
    scheduleExpiry();
    notifyForwardingChange();
}

void BundleProtocolAgent::recordTcpInterrupted(const BundleIdentity&)
{
    Enter_Method_Silent();
    if (!isUp())
        return;
    ++tcpInterrupted;
    purgeExpired(getCurrentDtnTime());
    scheduleExpiry();
    notifyForwardingChange();
}

BundleStore::Admission BundleProtocolAgent::acceptFragment(const std::vector<uint8_t>& wire, const BundleDecodeResult& decoded)
{
    const auto& primary = decoded.primary;
    const auto [offset, total] = *decoded.fragment;
    if (!maxReassemblyBytes || !services.count(primary.destination)) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    if (total > maxReassemblyBytes) {
        ++refused;
        return BundleStore::Admission::FULL;
    }
    const BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    if (store->containsIdentity(identity)) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
    }
    auto it = reassemblies.find(identity);
    if (it == reassemblies.end()) {
        if (reassemblies.size() >= maxReassemblies || total > maxReassemblyBytes - reassemblyBytes) {
            ++refused;
            return BundleStore::Admission::FULL;
        }
        const auto length = static_cast<size_t>(total);
        it = reassemblies.emplace(identity, Reassembly{primary.destination, decoded.expiryMs, length, 0, false,
                                                      std::vector<uint8_t>(length), std::vector<bool>(length), {}}).first;
        reassemblyBytes += length;
    }
    auto& assembly = it->second;
    if (assembly.destination != primary.destination || assembly.expiry != decoded.expiryMs || assembly.totalLength != total) {
        ++conflicts;
        return BundleStore::Admission::CONFLICT;
    }
    const auto reportSubject = enableDeletionReports && primary.requestDeletionReport ? &primary : nullptr;
    return mergeMaterial(identity, assembly, offset, wire.data() + decoded.payloadOffset, decoded.payloadLength, reportSubject);
}

BundleStore::Admission BundleProtocolAgent::acceptRefragmented(const std::vector<uint8_t>& wire, const BundleDecodeResult& parent, uint64_t nowMs)
{
    const auto identity = BundleIdentity::fromDecoded(parent);
    if (store->containsIdentity(identity)) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
    }
    if (!BundleEncoding::canRefragment(parent)) {
        ++refused;
        return BundleStore::Admission::INVALID;
    }
    const auto [offset, total] = *parent.fragment;
    const auto payload = wire.begin() + parent.payloadOffset;
    std::vector<std::vector<uint8_t>> children;
    for (size_t position = 0; position < parent.payloadLength;) {
        const auto size = std::min(refragmentPayloadBytes, parent.payloadLength - position);
        children.push_back(BundleEncoding::encode(parent.primary, {payload + position, payload + position + size},
                                                   BundleDecodeResult::Fragment{offset + position, total}));
        position += size;
    }
    std::vector<BundleIdentity> identities;
    const auto result = store->admitFragmentSet(std::move(children), nowMs, identities, &parent);
    if (result == BundleStore::Admission::CONFLICT)
        ++conflicts;
    else if (result == BundleStore::Admission::DUPLICATE)
        ++duplicates;
    else if (result != BundleStore::Admission::ACCEPTED)
        ++refused;
    else
        for (const auto& child : identities)
            handleAccepted(child, parent.primary.destination, nowMs);
    return result;
}

BundleStore::Admission BundleProtocolAgent::mergeMaterial(const BundleIdentity& identity, Reassembly& assembly,
                                                          size_t offset, const uint8_t *payload, size_t length,
                                                          const BundlePrimaryBlock *reportSubject)
{
    if (assembly.delivered) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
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
    if (filledBefore == assembly.filled) {
        ++duplicates;
        return BundleStore::Admission::DUPLICATE;
    }
    if (assembly.filled == assembly.totalLength) {
        reassemblyReportSubjects -= assembly.expiryReports.size();
        std::vector<BundleStore::ExpiredReportSubject>().swap(assembly.expiryReports);
        const auto& service = services.at(assembly.destination);
        if (service.active)
            deliverReassembly(identity, assembly, service.gateIndex);
    }
    else if (reportSubject) {
        if (reassemblyReportSubjects == maxReassemblyReportSubjects)
            ++deletionReportsRefused;
        else {
            assembly.expiryReports.push_back({*reportSubject, BundleFragmentExtent{offset, length}});
            ++reassemblyReportSubjects;
        }
    }
    return BundleStore::Admission::ACCEPTED;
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
    if (decoded.status != BundleDecodeStatus::ACCEPTED || decoded.ageBlock || decoded.hopCountBlock || decoded.previousNodeBlock ||
        decoded.primary.administrative || decoded.primary.requestsStatusReport() ||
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
                                        std::optional<BundleDecodeResult::AgeBlock> age, uint16_t credits, simtime_t creditExpiry,
                                        std::optional<BundleDecodeResult::HopCountBlock> hopCount,
                                        std::optional<BundleDecodeResult::PreviousNodeBlock> previousNodeRewrite, bool administrative)
{
    ++accepted;
    peakStoredBytes = std::max(peakStoredBytes, store->getByteCount());
    const auto service = services.find(destination);
    if (service == services.end()) {
        std::optional<simtime_t> routingDeletionExpiry;
        if ((deleteOnNoKnownRoute || deleteOnNoTimelyContact) && !administrative && !identity.fragmentExtent &&
            !BundleEncoding::isSameNode(destination, sourceEid))
            routingDeletionExpiry = SimTime::fromRaw((store->entries.at(identity).expiryMs - epochOffsetMs) * ticksPerMs);
        forwardingRecords.emplace(identity, ForwardingRecord{destination, simTime(), age, credits, creditExpiry, hopCount,
                                                              std::move(previousNodeRewrite), false, routingDeletionExpiry});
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
    if (enableDeliveryReports && decoded.primary.requestDeliveryReport)
        generateStatusReport(decoded.primary, BundleStatusAssertion::DELIVERY, nowMs);
}

void BundleProtocolAgent::reportHopLimitExceeded(const BundleDecodeResult& subject, uint64_t nowMs)
{
    if (!enableDeletionReports || !subject.primary.requestDeletionReport)
        return;
    const auto identity = BundleIdentity::fromDecoded(subject);
    if (hopLimitReportSubjects.count(identity))
        return;
    if (hopLimitReportSubjects.size() >= maxHopLimitReportSubjects) {
        ++deletionReportsRefused;
        return;
    }
    // Reserve the report independently of bundle admission. A valid copy may still arrive.
    hopLimitReportSubjects.emplace(identity, subject.expiryMs);
    generateStatusReport(subject.primary, BundleStatusAssertion::DELETION, nowMs, std::nullopt,
                         BundleStatusReason::HOP_LIMIT_EXCEEDED);
}

void BundleProtocolAgent::generateStatusReport(const BundlePrimaryBlock& subject, BundleStatusAssertion assertion, uint64_t nowMs,
                                               std::optional<BundleFragmentExtent> fragmentExtent,
                                               std::optional<BundleStatusReason> reason)
{
    const auto selectCounter = [assertion](size_t& reception, size_t& forwarding, size_t& delivery, size_t& deletion) -> size_t& {
        switch (assertion) {
            case BundleStatusAssertion::RECEPTION: return reception;
            case BundleStatusAssertion::FORWARDING: return forwarding;
            case BundleStatusAssertion::DELIVERY: return delivery;
            case BundleStatusAssertion::DELETION: return deletion;
        }
        throw cRuntimeError("Invalid bundle status assertion");
    };
    auto& refusedReports = selectCounter(receptionReportsRefused, forwardingReportsRefused, deliveryReportsRefused, deletionReportsRefused);
    if ((lastCreationMs == nowMs && lastSequence == UINT64_MAX) ||
        deliveryReportLifetimeMs >= UINT64_MAX - nowMs ||
        !isRepresentableExpiry(nowMs + deliveryReportLifetimeMs + 1)) {
        ++refusedReports;
        return;
    }
    const uint64_t sequence = lastCreationMs == nowMs ? lastSequence + 1 : 0;
    BundlePrimaryBlock primary{subject.reportTo, sourceEid, nowMs, sequence, deliveryReportLifetimeMs};
    primary.administrative = true;
    BundleStatusReport report{subject.source, subject.creationMs, subject.sequence, std::nullopt, assertion, fragmentExtent, reason};
    if (subject.reportStatusTime)
        report.statusTimeMs = nowMs;
    const auto result = store->admit(BundleEncoding::encode(primary, BundleEncoding::encodeStatusReport(report)), nowMs);
    if (!result.acceptedIdentity) {
        ++refusedReports;
        return;
    }
    lastCreationMs = nowMs;
    lastSequence = sequence;
    ++selectCounter(receptionReportsGenerated, forwardingReportsGenerated, deliveryReportsGenerated, deletionReportsGenerated);
    if (primary.destination == sourceEid) {
        ++accepted;
        receiveStatusReport(*result.acceptedIdentity, nowMs);
    }
    else
        handleAccepted(*result.acceptedIdentity, primary.destination, nowMs, std::nullopt, 0,
                       SIMTIME_ZERO, std::nullopt, std::nullopt, true);
}

void BundleProtocolAgent::receiveStatusReport(const BundleIdentity& identity, uint64_t nowMs)
{
    peakStoredBytes = std::max(peakStoredBytes, store->getByteCount());
    const auto wire = store->release(identity, nowMs);
    if (!wire)
        throw cRuntimeError("Status report missing after admission");
    const auto decoded = BundleEncoding::decode(*wire, nowMs);
    const auto& report = decoded.statusReport.value();
    if (report.assertion == BundleStatusAssertion::FORWARDING || report.assertion == BundleStatusAssertion::DELETION) {
        const bool deleted = report.assertion == BundleStatusAssertion::DELETION;
        ++(deleted ? deletionReportsReceived : forwardingReportsReceived);
        if (gate("dispositionReportOut")->getPathEndGate() == gate("dispositionReportOut"))
            return;
        auto indication = new BundleDispositionReportIndication("bundle disposition status report");
        indication->setReporter(decoded.primary.source.c_str());
        indication->setSubjectSource(report.subjectSource.c_str());
        indication->setSubjectCreationMs(report.subjectCreationMs);
        indication->setSubjectSequence(report.subjectSequence);
        if (report.fragmentExtent) {
            indication->setSubjectIsFragment(true);
            indication->setSubjectFragmentOffset(report.fragmentExtent->first);
            indication->setSubjectFragmentLength(report.fragmentExtent->second);
        }
        indication->setLifetimeExpired(report.reason == BundleStatusReason::LIFETIME_EXPIRED);
        indication->setReasonCode(static_cast<uint8_t>(report.reason.value()));
        indication->setHasStatusTime(report.statusTimeMs.has_value());
        indication->setStatusTimeMs(report.statusTimeMs.value_or(0));
        send(indication, "dispositionReportOut");
        return;
    }
    if (report.assertion == BundleStatusAssertion::RECEPTION) {
        ++receptionReportsReceived;
        if (gate("receptionReportOut")->getPathEndGate() == gate("receptionReportOut"))
            return;
        auto indication = new BundleReceptionReportIndication("bundle reception status report");
        indication->setReporter(decoded.primary.source.c_str());
        indication->setSubjectSource(report.subjectSource.c_str());
        indication->setSubjectCreationMs(report.subjectCreationMs);
        indication->setSubjectSequence(report.subjectSequence);
        if (report.fragmentExtent) {
            indication->setSubjectIsFragment(true);
            indication->setSubjectFragmentOffset(report.fragmentExtent->first);
            indication->setSubjectFragmentLength(report.fragmentExtent->second);
        }
        indication->setHasReceptionTime(report.statusTimeMs.has_value());
        indication->setReceptionTimeMs(report.statusTimeMs.value_or(0));
        send(indication, "receptionReportOut");
        return;
    }
    ++deliveryReportsReceived;
    std::unique_ptr<Packet> deliveredObservation;
    if (retireDeliveredBundles && !report.fragmentExtent) {
        const BundleIdentity subject{report.subjectSource, report.subjectCreationMs, report.subjectSequence};
        const auto record = forwardingRecords.find(subject);
        const auto subjectWire = store->findWire(subject);
        if (record != forwardingRecords.end() && subjectWire &&
            BundleEncoding::isSameNode(decoded.primary.source, record->second.destination)) {
            const auto subjectDecoded = BundleEncoding::decode(*subjectWire, nowMs);
            if (subjectDecoded.status == BundleDecodeStatus::ACCEPTED && !subjectDecoded.primary.administrative &&
                subjectDecoded.primary.requestDeliveryReport && subjectDecoded.primary.reportTo == sourceEid) {
                deliveredObservation = std::make_unique<Packet>("deliveredBundle");
                const auto begin = subjectWire->begin() + subjectDecoded.payloadOffset;
                deliveredObservation->insertAtBack(makeShared<BytesChunk>(
                    std::vector<uint8_t>(begin, begin + subjectDecoded.payloadLength)));
                if (!store->release(subject, nowMs))
                    throw cRuntimeError("Delivered bundle disappeared from store");
                forwardingRecords.erase(record);
                ++retiredDeliveredBundles;
                scheduleExpiry();
                notifyForwardingChange();
            }
        }
    }
    if (gate("deliveryReportOut")->getPathEndGate() != gate("deliveryReportOut")) {
        auto indication = new BundleDeliveryReportIndication("bundle delivery status report");
        indication->setReporter(decoded.primary.source.c_str());
        indication->setSubjectSource(report.subjectSource.c_str());
        indication->setSubjectCreationMs(report.subjectCreationMs);
        indication->setSubjectSequence(report.subjectSequence);
        indication->setHasDeliveryTime(report.statusTimeMs.has_value());
        indication->setDeliveryTimeMs(report.statusTimeMs.value_or(0));
        send(indication, "deliveryReportOut");
    }
    // The notification borrows an independent payload after the store, queue,
    // counters and timers are updated. Listeners may inspect or re-enter.
    if (deliveredObservation)
        emit(registerSignal("deliveredBundle"), deliveredObservation.get());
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
    if (acceptBpsecWaypointHopCount && (!security || !security->protectsPrimary() || security->encryptsPayload() ||
                                        services.empty() || !producerIds.empty()))
        throw cRuntimeError("The BPSec waypoint destination requires a primary-and-payload integrity consumer");
    if (security && (security->getLocalNode() != sourceEid || initialCredits || fragmentPayloadBytes ||
        maxReassemblyBytes || forwardFragments || statusReportsEnabled()))
        throw cRuntimeError("Bundle security requires an end-to-end whole-bundle agent with the configured administrative endpoint");
    if (initialCredits && creditAgentStarted)
        throw cRuntimeError("Spray-and-Wait agent has volatile credits and cannot restart");
    creditAgentStarted = true;
    if ((*par("exportQueueFile").stringValue() || *par("importQueueFile").stringValue()) &&
        (security || statusReportsEnabled() || deleteOnNoKnownRoute || deleteOnNoTimelyContact || !services.empty()))
        throw cRuntimeError("Queue transfer requires a plain origin agent without reports, local services or route deletion");
    if (storeOffline) {
        if (!storeRestarts && *par("importQueueFile").stringValue())
            importQueue(par("importQueueFile").stringValue());
        // Charge downtime against the original lifetime before any contact
        // can inspect a record. Offline expiry generates no network traffic.
        auto before = expired;
        purgeExpired(getCurrentDtnTime(), false);
        expiredOffline += expired - before;
        recoveredRecords += store->getRecordCount();
        recoveredRetiredIdentities += store->getTombstoneCount() - store->getRecordCount();
        storeRestarts++;
        storeOffline = false;
        scheduleExpiry();
        notifyForwardingChange();
    }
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
    if (persistentStore) {
        if (storeOffline) {
            auto before = expired;
            purgeExpired(getCurrentDtnTime(), false);
            expiredOffline += expired - before;
        }
        recordScalar("storeRestarts", storeRestarts);
        recordScalar("recoveredRecords", recoveredRecords);
        recordScalar("recoveredRetiredIdentities", recoveredRetiredIdentities);
        recordScalar("expiredOffline", expiredOffline);
    }
    recordScalar("accepted", accepted);
    recordScalar("refused", refused);
    recordScalar("duplicates", duplicates);
    recordScalar("conflicts", conflicts);
    recordScalar("delivered", delivered);
    recordScalar("expired", expired);
    recordScalar("expiredBytes", expiredBytes);
    if (deleteOnNoKnownRoute)
        recordScalar("deletedNoKnownRoute", deletedNoKnownRoute);
    if (deleteOnNoTimelyContact)
        recordScalar("deletedNoTimelyContact", deletedNoTimelyContact);
    if (deleteOnNoKnownRoute || deleteOnNoTimelyContact)
        recordScalar("routingDeletionReplays", routingDeletionReplays);
    if (maxDataBundleResidenceMs)
        recordScalar("trafficParedReplays", trafficParedReplays);
    recordScalar("peakStoredBytes", peakStoredBytes);
    recordScalar("stoppedDiscards", stoppedDiscards);
    recordScalar("storedRecords", store->getRecordCount());
    if (retireDeliveredBundles)
        recordScalar("retiredDeliveredBundles", retiredDeliveredBundles);
    recordScalar("storedBytes", store->getByteCount());
    recordScalar("tombstones", store->getTombstoneCount());
    recordScalar("udpSubmitted", udpSubmitted);
    recordScalar("udpRefused", udpRefused);
    if (tcpInterrupted)
        recordScalar("tcpInterrupted", tcpInterrupted);
    if (maxReassemblyBytes)
        recordScalar("reassembledDelivered", reassembledDelivered);
    if (enableDeliveryReports) {
        recordScalar("deliveryReportsGenerated", deliveryReportsGenerated);
        recordScalar("deliveryReportsReceived", deliveryReportsReceived);
        recordScalar("deliveryReportsRefused", deliveryReportsRefused);
    }
    if (enableReceptionReports) {
        recordScalar("receptionReportsGenerated", receptionReportsGenerated);
        recordScalar("receptionReportsReceived", receptionReportsReceived);
        recordScalar("receptionReportsRefused", receptionReportsRefused);
    }
    if (enableForwardingReports) {
        recordScalar("forwardingReportsGenerated", forwardingReportsGenerated);
        recordScalar("forwardingReportsReceived", forwardingReportsReceived);
        recordScalar("forwardingReportsRefused", forwardingReportsRefused);
    }
    if (enableDeletionReports) {
        recordScalar("deletionReportsGenerated", deletionReportsGenerated);
        recordScalar("deletionReportsReceived", deletionReportsReceived);
        recordScalar("deletionReportsRefused", deletionReportsRefused);
    }
    ASSERT(accepted + reassembledDelivered == delivered + deliveryReportsReceived + receptionReportsReceived +
           forwardingReportsReceived + deletionReportsReceived +
           expired + deletedNoKnownRoute + deletedNoTimelyContact + retiredDeliveredBundles + stoppedDiscards + store->getRecordCount());
}

} // namespace inet::dtn
