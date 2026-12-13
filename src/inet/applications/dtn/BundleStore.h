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

/**
 * @ingroup maritime_dtn
 *
 * Keys duplicate detection by source and creation identity with fragment information where
 * applicable.
 */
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

/**
 * @ingroup maritime_dtn
 *
 * Retains serialized bundles within configured limits and tracks their identities. Admission and
 * release govern storage occupancy independently of local application delivery.
 */
class INET_API BundleStore
{
  public:
    enum class Admission { ACCEPTED, INVALID, DUPLICATE, CONFLICT, FULL, ROUTING_DELETED, TRAFFIC_PARED };

    /**
     * Distinguishes wire validation from the storage outcome and carries the accepted identity
     * when available.
     */
    struct AdmissionResult
    {
        Admission outcome;
        BundleDecodeStatus wireStatus;
        std::optional<BundleIdentity> acceptedIdentity;
    };

    /** Preserves the information needed for a deletion report after storage has been reclaimed. */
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
    /** Include retired identities retained for duplicate suppression. */
    bool containsIdentity(const BundleIdentity& identity) const { return entries.count(identity) != 0; }
    /** Require the serialized bundle to still be present. */
    bool containsRecord(const BundleIdentity& identity) const;
    /** Borrow the stored bytes until removal or release. A missing or retired record yields null. */
    const std::vector<uint8_t> *findWire(const BundleIdentity& identity) const;
    /**
     * Validate the serialized bundle before storage. The optional expiry cap limits local
     * residence and fragments require explicit support.
     */
    AdmissionResult admit(std::vector<uint8_t>&& wire, uint64_t nowMs, std::optional<uint64_t> expiryCap = std::nullopt,
                          bool supportFragments = false);
    /**
     * Check a set of fragments together before admitting it. Supply the decoded parent when
     * splitting an existing fragment.
     */
    Admission admitFragmentSet(std::vector<std::vector<uint8_t>>&& wires, uint64_t nowMs,
                               std::vector<BundleIdentity>& identities, const BundleDecodeResult *parent = nullptr);
    /** Transfer the unexpired bytes to the caller while retaining the identity for duplicate checks. */
    std::optional<std::vector<uint8_t>> release(const BundleIdentity& identity, uint64_t nowMs);
    /** Remove entries due by nowMs and return the number of live records removed. */
    size_t expire(uint64_t nowMs, std::vector<ExpiredReportSubject> *reportSubjects = nullptr);
    /**
     * Return the earliest expiry in DTN milliseconds, including retained identities without
     * payload bytes.
     */
    std::optional<uint64_t> getNextExpiry() const;
    /** Discard both live records and the duplicate suppression history. */
    void clear();
    size_t getRecordCount() const { return recordCount; }
    /** Count all tracked identities, including those that still have stored bytes. */
    size_t getTombstoneCount() const { return entries.size(); }
    size_t getByteCount() const { return byteCount; }
};

} // namespace inet::dtn

#endif
