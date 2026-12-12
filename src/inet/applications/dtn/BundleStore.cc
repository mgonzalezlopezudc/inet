//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/dtn/BundleStore.h"

#include <algorithm>
#include <stdexcept>

namespace inet::dtn {

BundleStore::BundleStore(size_t maxRecords, size_t maxTombstones, size_t maxBytes) :
    maxRecords(maxRecords), maxTombstones(maxTombstones), maxBytes(maxBytes)
{
    if (maxRecords == 0 || maxTombstones == 0 || maxBytes == 0)
        throw std::invalid_argument("bundle store capacities must be positive");
}

bool BundleStore::hasCapacity(size_t wireBytes) const
{
    return recordCount < maxRecords && entries.size() < maxTombstones && wireBytes <= maxBytes - byteCount;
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

BundleStore::AdmissionResult BundleStore::admit(std::vector<uint8_t>&& wire, uint64_t nowMs, std::optional<uint64_t> expiryCap)
{
    expire(nowMs);
    auto decoded = BundleEncoding::decode(wire, nowMs);
    if (decoded.status != BundleDecodeStatus::ACCEPTED)
        return {Admission::INVALID, decoded.status, std::nullopt};
    const auto expires = std::min(decoded.expiryMs, expiryCap.value_or(decoded.expiryMs));
    if (expires <= nowMs)
        return {Admission::INVALID, BundleDecodeStatus::EXPIRED, std::nullopt};
    const auto& primary = decoded.primary;
    BundleIdentity identity{primary.source, primary.creationMs, primary.sequence};
    auto existing = entries.find(identity);
    if (existing != entries.end()) {
        const auto& retained = existing->second.wire;
        return {retained && *retained != wire ? Admission::CONFLICT : Admission::DUPLICATE,
                decoded.status, std::nullopt};
    }
    if (!hasCapacity(wire.size()))
        return {Admission::FULL, decoded.status, std::nullopt};

    // Both capacities share one entry. Its bytes may be released earlier than its identity.
    size_t size = wire.size();
    entries.emplace(identity, Entry{expires, std::move(wire)});
    recordCount++;
    byteCount += size;
    return {Admission::ACCEPTED, decoded.status, std::move(identity)};
}

std::optional<std::vector<uint8_t>> BundleStore::release(const BundleIdentity& identity, uint64_t nowMs)
{
    expire(nowMs);
    auto existing = entries.find(identity);
    if (existing == entries.end() || !existing->second.wire)
        return std::nullopt;
    auto& wire = existing->second.wire;
    byteCount -= wire->size();
    recordCount--;
    auto result = std::move(wire);
    wire.reset();
    return result;
}

size_t BundleStore::expire(uint64_t nowMs)
{
    size_t expiredRecords = 0;
    for (auto it = entries.begin(); it != entries.end();) {
        if (nowMs < it->second.expiryMs) {
            ++it;
            continue;
        }
        if (it->second.wire) {
            byteCount -= it->second.wire->size();
            recordCount--;
            expiredRecords++;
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
