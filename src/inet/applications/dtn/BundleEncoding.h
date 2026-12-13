//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLEENCODING_H
#define __INET_BUNDLEENCODING_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::dtn {

class IBundleSecurity;

/**
 * @ingroup maritime_dtn
 *
 * Carries the endpoints, creation timestamp, lifetime and status report flags shared by the bundle
 * codec and store.
 */
struct BundlePrimaryBlock
{
    std::string destination;
    std::string source;
    uint64_t creationMs = 0;
    uint64_t sequence = 0;
    uint64_t lifetimeMs = 0;
    std::string reportTo = "dtn:none";
    bool requestDeliveryReport = false;
    bool reportStatusTime = false;
    bool administrative = false;
    bool requestReceptionReport = false;
    bool requestForwardingReport = false;
    bool requestDeletionReport = false;

    bool requestsStatusReport() const
    {
        return requestReceptionReport || requestForwardingReport || requestDeliveryReport || requestDeletionReport;
    }
};

/**
 * @ingroup maritime_dtn
 *
 * Identifies the processing event that a bundle status report describes.
 */
enum class BundleStatusAssertion { RECEPTION = 0, FORWARDING = 1, DELIVERY = 2, DELETION = 3 };

/**
 * @ingroup maritime_dtn
 *
 * Explains why the reporting node took the indicated action on the subject bundle.
 */
enum class BundleStatusReason : uint8_t {
    NO_ADDITIONAL_INFORMATION = 0,
    LIFETIME_EXPIRED = 1,
    NO_KNOWN_ROUTE = 6,
    NO_TIMELY_CONTACT = 7,
    HOP_LIMIT_EXCEEDED = 9,
    TRAFFIC_PARED = 10
};

using BundleFragmentExtent = std::pair<uint64_t, uint64_t>;

/**
 * @ingroup maritime_dtn
 *
 * Relates a status assertion to the original bundle so the source can match a report to its
 * submission.
 */
struct BundleStatusReport
{
    std::string subjectSource;
    uint64_t subjectCreationMs;
    uint64_t subjectSequence;
    std::optional<uint64_t> statusTimeMs;
    BundleStatusAssertion assertion;
    std::optional<BundleFragmentExtent> fragmentExtent = std::nullopt;
    std::optional<BundleStatusReason> reason = std::nullopt;
};

/**
 * @ingroup maritime_dtn
 *
 * Classifies the outcome of examining a serialized bundle before admission or forwarding.
 */
enum class BundleDecodeStatus
{
    ACCEPTED,
    MALFORMED,
    BAD_CRC,
    UNSUPPORTED,
    UNSUPPORTED_UNVALIDATED,
    OVERSIZE,
    INVALID_TIME,
    EXPIRED
};

/**
 * @ingroup maritime_dtn
 *
 * Describes a decoded bundle using offsets into the original wire image. Check the decode status
 * before using those offsets and keep the bytes unchanged.
 */
struct BundleDecodeResult
{
    /** Locates the payload in the original application data unit by byte offset and total length. */
    struct Fragment
    {
        uint64_t offset;
        uint64_t totalAduLength;
    };

    /** Locates the serialized age field so a relay can add residence time in milliseconds. */
    struct AgeBlock
    {
        uint64_t valueMs;
        size_t start;
        size_t dataField;
        size_t end;
    };

    /** Records the hop limit, current count and wire offsets needed to update the block. */
    struct HopCountBlock
    {
        uint64_t limit;
        uint64_t count;
        size_t start;
        size_t dataField;
        size_t end;
    };

    /**
     * Identifies the previous node and the extent of its serialized block for replacement on
     * forwarding.
     */
    struct PreviousNodeBlock
    {
        std::string nodeEid;
        uint64_t number;
        size_t start;
        size_t end;
    };

    BundleDecodeStatus status = BundleDecodeStatus::MALFORMED;
    BundlePrimaryBlock primary;
    uint64_t expiryMs = 0;
    std::optional<AgeBlock> ageBlock;
    std::optional<HopCountBlock> hopCountBlock;
    std::optional<PreviousNodeBlock> previousNodeBlock;
    uint64_t firstUnusedBlockNumber = 2;
    std::optional<Fragment> fragment;
    std::optional<BundleStatusReport> statusReport;
    uint64_t rawPrimaryFlags = 0;
    uint64_t rawPayloadFlags = 0;
    size_t payloadOffset = 0;
    size_t payloadLength = 0;
    size_t primaryEnd = 0;
    size_t payloadBlockStart = 0;
};

/**
 * @ingroup maritime_dtn
 *
 * Encodes and validates the modeled BPv7 subset. Relays can update forwarding blocks using a
 * successful decode of the same bytes. Decode the new wire image again before reusing offsets.
 */
class INET_API BundleEncoding
{
  public:
    static constexpr size_t MAX_BUNDLE_BYTES = 65507;

    static bool isSupportedSource(const std::string& eid);
    static bool isSupportedDestination(const std::string& eid);
    static std::optional<std::string> normalizeEndpoint(const std::string& eid, bool source);
    static std::optional<std::string> normalizeAdministrativeEndpoint(const std::string& eid);
    static std::vector<uint8_t> encodeStatusReport(const BundleStatusReport& report);
    static bool canRefragment(const BundleDecodeResult& decoded);
    static bool isSameNode(const std::string& first, const std::string& second);
    static size_t getEncodedSize(const BundlePrimaryBlock& primary, size_t payloadLength,
                                 std::optional<BundleDecodeResult::Fragment> fragment = std::nullopt);
    static std::vector<uint8_t> encode(const BundlePrimaryBlock& primary, const std::vector<uint8_t>& payload,
                                       std::optional<BundleDecodeResult::Fragment> fragment = std::nullopt);
    /// The block offsets come from a successful decode of the same wire.
    static std::optional<std::vector<uint8_t>> advanceAge(const std::vector<uint8_t>& wire,
                                                         const BundleDecodeResult::AgeBlock& age, uint64_t residenceMs);
    static std::optional<std::vector<uint8_t>> advanceForwardingExtensions(
        const std::vector<uint8_t>& wire, const std::optional<BundleDecodeResult::AgeBlock>& age,
        uint64_t residenceMs, const std::optional<BundleDecodeResult::HopCountBlock>& hop,
        const std::optional<BundleDecodeResult::PreviousNodeBlock>& previousNode = std::nullopt);
    /// On success the payload offsets refer to wire. The caller retains those bytes unchanged for relaying.
    static BundleDecodeResult decode(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                     size_t maxBytes = MAX_BUNDLE_BYTES, bool supportFragments = false);
    /// Checks the bounded BIB and Hop Count shape without verifying either integrity result.
    static BundleDecodeResult decodeProtectedWaypoint(const std::vector<uint8_t>& wire, uint64_t nowMs);
    /// The local security acceptor verifies protection before reconstructing a plain bundle for delivery.
    static std::optional<std::vector<uint8_t>> openProtected(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                             const IBundleSecurity& security);
    static std::optional<std::vector<uint8_t>> openProtected(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                             const IBundleSecurity& security, bool allowWaypointHopCount);
    static std::optional<std::vector<uint8_t>> protect(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                       IBundleSecurity& security);
};

} // namespace inet::dtn

#endif
