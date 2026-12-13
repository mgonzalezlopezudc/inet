//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/dtn/BundleStore.h"

#include <algorithm>
#include <stdexcept>

namespace inet::dtn {

BundleIdentity BundleIdentity::fromDecoded(const BundleDecodeResult& decoded)
{
    const auto& primary = decoded.primary;
    BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    if (decoded.fragment)
        identity.fragmentExtent.emplace(decoded.fragment->offset, decoded.payloadLength);
    return identity;
}

BundleStore::BundleStore(size_t maxRecords, size_t maxTombstones, size_t maxBytes) :
    maxRecords(maxRecords), maxTombstones(maxTombstones), maxBytes(maxBytes)
{
    if (maxRecords == 0 || maxTombstones == 0 || maxBytes == 0)
        throw std::invalid_argument("bundle store capacities must be positive");
}

bool BundleStore::hasCapacity(size_t wireBytes, size_t count) const
{
    return count <= maxRecords - recordCount && count <= maxTombstones - entries.size() &&
           wireBytes <= maxBytes - byteCount;
}

bool BundleStore::containsRecord(const BundleIdentity& identity) const
{
    return findWire(identity) != nullptr;
}

const std::vector<uint8_t> *BundleStore::findWire(const BundleIdentity& identity) const
{
    const auto entry = entries.find(identity);
    return entry != entries.end() && entry->second.wire ? &*entry->second.wire : nullptr;
}

bool BundleStore::equalExceptPreviousNode(const std::vector<uint8_t>& first, BlockRange firstNode,
                                         const std::vector<uint8_t>& second, BlockRange secondNode)
{
    if (firstNode.first > secondNode.first)
        return equalExceptPreviousNode(second, secondNode, first, firstNode);
    const auto [firstStart, firstEnd] = firstNode;
    const auto [secondStart, secondEnd] = secondNode;
    // Compare the projected wire in three slices, even when the block moved.
    const auto firstTail = firstEnd + (secondStart - firstStart);
    return firstTail <= first.size() && first.size() - firstTail == second.size() - secondEnd &&
           std::equal(first.begin(), first.begin() + firstStart, second.begin()) &&
           std::equal(first.begin() + firstEnd, first.begin() + firstTail, second.begin() + firstStart) &&
           std::equal(first.begin() + firstTail, first.end(), second.begin() + secondEnd);
}

BundleStore::AdmissionResult BundleStore::admit(std::vector<uint8_t>&& wire, uint64_t nowMs, std::optional<uint64_t> expiryCap,
                                              bool supportFragments)
{
    const auto decoded = BundleEncoding::decode(wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, supportFragments);
    return admitDecoded(std::move(wire), decoded, nowMs, expiryCap);
}

BundleStore::AdmissionResult BundleStore::admitDecoded(std::vector<uint8_t>&& wire, const BundleDecodeResult& decoded,
                                                      uint64_t nowMs, std::optional<uint64_t> expiryCap, bool trafficParing)
{
    expire(nowMs);
    if (decoded.status != BundleDecodeStatus::ACCEPTED)
        return {Admission::INVALID, decoded.status, std::nullopt};
    const auto expires = std::min(decoded.expiryMs, expiryCap.value_or(decoded.expiryMs));
    if (expires <= nowMs)
        return {Admission::INVALID, BundleDecodeStatus::EXPIRED, std::nullopt};
    const auto identity = BundleIdentity::fromDecoded(decoded);
    const BlockRange previousNode = decoded.previousNodeBlock
        ? BlockRange{decoded.previousNodeBlock->start, decoded.previousNodeBlock->end} : BlockRange{};
    auto existing = entries.find(identity);
    if (existing != entries.end()) {
        const auto& retained = existing->second;
        if (retained.disposition == ReleaseDisposition::ROUTING_DELETED)
            return {Admission::ROUTING_DELETED, decoded.status, std::nullopt};
        if (retained.disposition == ReleaseDisposition::TRAFFIC_PARED)
            return {Admission::TRAFFIC_PARED, decoded.status, std::nullopt};
        const bool duplicate = !retained.wire || equalExceptPreviousNode(*retained.wire, retained.previousNode, wire, previousNode);
        return {duplicate ? Admission::DUPLICATE : Admission::CONFLICT, decoded.status, std::nullopt};
    }
    if (!hasCapacity(wire.size()))
        return {Admission::FULL, decoded.status, std::nullopt};

    // Both capacities share one entry. Its bytes may be released earlier than its identity.
    size_t size = wire.size();
    const auto originalExpiry = trafficParing && expires < decoded.expiryMs ? std::optional(decoded.expiryMs) : std::nullopt;
    entries.emplace(identity, Entry{expires, std::move(wire), previousNode, ReleaseDisposition::COMPLETED, originalExpiry});
    recordCount++;
    byteCount += size;
    return {Admission::ACCEPTED, decoded.status, identity};
}

BundleStore::Admission BundleStore::admitFragmentSet(std::vector<std::vector<uint8_t>>&& wires, uint64_t nowMs,
                                                     std::vector<BundleIdentity>& identities, const BundleDecodeResult *parent)
{
    expire(nowMs);
    if (wires.empty() || (parent && (wires.size() < 2 || !parent->fragment || parent->expiryMs <= nowMs)))
        return Admission::INVALID;
    std::optional<BundleIdentity> parentIdentity;
    if (parent) {
        parentIdentity = BundleIdentity::fromDecoded(*parent);
        if (entries.count(*parentIdentity))
            return Admission::DUPLICATE;
    }
    std::map<BundleIdentity, Entry> staged;
    std::vector<BundleIdentity> stagedIdentities;
    size_t total = 0;
    uint64_t nextOffset = parent ? parent->fragment->offset : 0;
    std::optional<BundleDecodeResult> first;
    for (auto& wire : wires) {
        auto decoded = BundleEncoding::decode(wire, nowMs, BundleEncoding::MAX_BUNDLE_BYTES, true);
        if (decoded.status != BundleDecodeStatus::ACCEPTED || !decoded.fragment || decoded.fragment->offset != nextOffset)
            return Admission::INVALID;
        const auto reference = parent ? parent : first ? &*first : nullptr;
        if (reference) {
            const auto& original = reference->primary;
            const auto& current = decoded.primary;
            if (current.source != original.source || current.destination != original.destination ||
                current.creationMs != original.creationMs || current.sequence != original.sequence ||
                current.lifetimeMs != original.lifetimeMs ||
                decoded.fragment->totalAduLength != reference->fragment->totalAduLength)
                return Admission::INVALID;
        }
        else
            first = decoded;
        nextOffset += decoded.payloadLength;
        auto identity = BundleIdentity::fromDecoded(decoded);
        const auto existing = entries.find(identity);
        if (existing != entries.end()) {
            if (!parent || !existing->second.wire || *existing->second.wire != wire)
                return Admission::CONFLICT;
            continue;
        }
        if (wire.size() > maxBytes - total || !hasCapacity(total + wire.size(), stagedIdentities.size() + 1))
            return Admission::FULL;
        total += wire.size();
        staged.emplace(identity, Entry{decoded.expiryMs, std::move(wire)});
        stagedIdentities.push_back(std::move(identity));
    }
    if (nextOffset != (parent ? parent->fragment->offset + parent->payloadLength : first->fragment->totalAduLength))
        return Admission::INVALID;
    if (parentIdentity) {
        if (staged.size() >= maxTombstones - entries.size())
            return Admission::FULL;
        staged.emplace(*parentIdentity, Entry{parent->expiryMs, std::nullopt});
    }
    entries.merge(staged);
    recordCount += stagedIdentities.size();
    byteCount += total;
    identities = std::move(stagedIdentities);
    return Admission::ACCEPTED;
}

std::optional<std::vector<uint8_t>> BundleStore::release(const BundleIdentity& identity, uint64_t nowMs)
{
    return release(identity, nowMs, ReleaseDisposition::COMPLETED);
}

void BundleStore::Entry::retire(ReleaseDisposition reason)
{
    wire.reset();
    previousNode = {};
    disposition = reason;
    if (originalExpiryMs) {
        expiryMs = *originalExpiryMs;
        originalExpiryMs.reset();
    }
}

std::optional<std::vector<uint8_t>> BundleStore::release(const BundleIdentity& identity, uint64_t nowMs, ReleaseDisposition disposition)
{
    expire(nowMs);
    auto existing = entries.find(identity);
    if (existing == entries.end() || !existing->second.wire)
        return std::nullopt;
    byteCount -= existing->second.wire->size();
    recordCount--;
    auto result = std::move(existing->second.wire);
    existing->second.retire(disposition);
    return result;
}

size_t BundleStore::expire(uint64_t nowMs, std::vector<ExpiredReportSubject> *reportSubjects)
{
    size_t expiredRecords = 0;
    for (auto it = entries.begin(); it != entries.end();) {
        auto& entry = it->second;
        if (nowMs < entry.expiryMs) {
            ++it;
            continue;
        }
        if (entry.wire) {
            if (reportSubjects) {
                // This copy passed admission and remained valid through the preceding millisecond.
                auto decoded = BundleEncoding::decode(*entry.wire, entry.expiryMs - 1,
                                                      BundleEncoding::MAX_BUNDLE_BYTES, it->first.fragmentExtent.has_value());
                if (decoded.primary.requestDeletionReport) {
                    const auto reason = entry.originalExpiryMs ? std::optional(BundleStatusReason::TRAFFIC_PARED) : std::nullopt;
                    reportSubjects->push_back({std::move(decoded.primary), it->first.fragmentExtent, reason});
                }
            }
            byteCount -= entry.wire->size();
            recordCount--;
            expiredRecords++;
            if (entry.originalExpiryMs) {
                entry.retire(ReleaseDisposition::TRAFFIC_PARED);
                if (nowMs < entry.expiryMs) {
                    ++it;
                    continue;
                }
            }
        }
        it = entries.erase(it);
    }
    return expiredRecords;
}

std::optional<uint64_t> BundleStore::getNextExpiry() const
{
    std::optional<uint64_t> earliest;
    for (const auto& entry : entries) {
        if (!earliest || entry.second.expiryMs < *earliest)
            earliest = entry.second.expiryMs;
    }
    return earliest;
}

void BundleStore::clear()
{
    entries.clear();
    byteCount = recordCount = 0;
}

} // namespace inet::dtn
