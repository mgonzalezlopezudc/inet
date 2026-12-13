//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLESTORE_H
#define __INET_BUNDLESTORE_H

#include <map>
#include <optional>
#include <tuple>

#include "inet/applications/dtn/BundleEncoding.h"

namespace inet::dtn {

struct BundleIdentity
{
    std::string source;
    uint64_t creationMs;
    uint64_t sequence;
    std::optional<BundleFragmentExtent> fragmentExtent = std::nullopt;

    static BundleIdentity fromDecoded(const BundleDecodeResult& decoded);

    bool operator<(const BundleIdentity& other) const
    {
        return std::tie(source, creationMs, sequence, fragmentExtent) <
               std::tie(other.source, other.creationMs, other.sequence, other.fragmentExtent);
    }
};

class INET_API BundleStore
{
  public:
    enum class Admission { ACCEPTED, INVALID, DUPLICATE, CONFLICT, FULL, ROUTING_DELETED, TRAFFIC_PARED };

    struct AdmissionResult
    {
        Admission outcome;
        BundleDecodeStatus wireStatus;
        std::optional<BundleIdentity> acceptedIdentity;
    };

    struct ExpiredReportSubject
    {
        BundlePrimaryBlock primary;
        std::optional<BundleFragmentExtent> fragmentExtent;
        std::optional<BundleStatusReason> reason = std::nullopt;
    };

  private:
    friend class BundleProtocolAgent;

    using BlockRange = std::pair<size_t, size_t>;
    enum class ReleaseDisposition { COMPLETED, ROUTING_DELETED, TRAFFIC_PARED };

    struct Entry
    {
        uint64_t expiryMs;
        std::optional<std::vector<uint8_t>> wire;
        BlockRange previousNode{};
        ReleaseDisposition disposition = ReleaseDisposition::COMPLETED;
        std::optional<uint64_t> originalExpiryMs = std::nullopt;

        void retire(ReleaseDisposition reason);
    };

    static bool equalExceptPreviousNode(const std::vector<uint8_t>& first, BlockRange firstNode,
                                        const std::vector<uint8_t>& second, BlockRange secondNode);
    AdmissionResult admitDecoded(std::vector<uint8_t>&& wire, const BundleDecodeResult& decoded, uint64_t nowMs,
                                 std::optional<uint64_t> expiryCap, bool trafficParing = false);
    std::optional<std::vector<uint8_t>> release(const BundleIdentity& identity, uint64_t nowMs, ReleaseDisposition disposition);

    std::map<BundleIdentity, Entry> entries;
    size_t maxRecords, maxTombstones, maxBytes;
    size_t recordCount = 0;
    size_t byteCount = 0;

  public:
    explicit BundleStore(size_t maxRecords = 128, size_t maxTombstones = 128, size_t maxBytes = 1024 * 1024);
    bool hasCapacity(size_t wireBytes, size_t count = 1) const;
    bool containsIdentity(const BundleIdentity& identity) const { return entries.count(identity) != 0; }
    bool containsRecord(const BundleIdentity& identity) const;
    const std::vector<uint8_t> *findWire(const BundleIdentity& identity) const;
    AdmissionResult admit(std::vector<uint8_t>&& wire, uint64_t nowMs, std::optional<uint64_t> expiryCap = std::nullopt,
                          bool supportFragments = false);
    Admission admitFragmentSet(std::vector<std::vector<uint8_t>>&& wires, uint64_t nowMs,
                               std::vector<BundleIdentity>& identities, const BundleDecodeResult *parent = nullptr);
    std::optional<std::vector<uint8_t>> release(const BundleIdentity& identity, uint64_t nowMs);
    size_t expire(uint64_t nowMs, std::vector<ExpiredReportSubject> *reportSubjects = nullptr);
    std::optional<uint64_t> getNextExpiry() const;
    void clear();
    size_t getRecordCount() const { return recordCount; }
    size_t getTombstoneCount() const { return entries.size(); }
    size_t getByteCount() const { return byteCount; }
};

} // namespace inet::dtn

#endif
