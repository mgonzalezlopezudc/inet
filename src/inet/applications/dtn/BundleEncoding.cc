//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/dtn/BundleEncoding.h"
#include "inet/applications/dtn/IBundleSecurity.h"

#include <algorithm>
#include <charconv>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>
#include <tuple>

#include "inet/common/checksum/Checksum.h"

namespace inet::dtn {

namespace {

constexpr uint8_t ARRAY = 4;
constexpr uint8_t BYTES = 2;
constexpr uint8_t TEXT = 3;
constexpr uint8_t BREAK = 0xff;
constexpr uint8_t INDEFINITE_ARRAY = 0x9f;
constexpr uint8_t IS_FRAGMENT = 1;
constexpr uint8_t IS_ADMINISTRATIVE = 2;
constexpr uint64_t MUST_NOT_FRAGMENT = 4;
constexpr uint64_t REPORT_STATUS_TIME = 0x40;
constexpr uint64_t REPORT_RECEPTION = 0x4000;
constexpr uint64_t REPORT_FORWARDING = 0x10000;
constexpr uint64_t REPORT_DELIVERY = 0x20000;
constexpr uint64_t REPORT_DELETION = 0x40000;
constexpr uint64_t REPORT_REQUESTS = 0x74000;
constexpr uint64_t REFRAGMENTABLE_FLAGS = IS_FRAGMENT | REPORT_STATUS_TIME | REPORT_RECEPTION | REPORT_FORWARDING | REPORT_DELETION;
constexpr uint64_t UNSUPPORTED_PRIMARY_FLAGS = 0x74063;
constexpr uint64_t UNSUPPORTED_CANONICAL_FLAGS = 0x17;
constexpr uint64_t REMOVE_IF_UNPROCESSED = 0x10;
constexpr uint8_t BIB = 11;
constexpr uint8_t BCB = 12;
constexpr uint8_t SECURITY_NUMBER = 2;
constexpr uint8_t SECURITY_SCOPE = 7;

bool validStatusReason(BundleStatusAssertion assertion, uint64_t reason, bool fragment)
{
    if (assertion == BundleStatusAssertion::DELETION)
        return reason == static_cast<uint8_t>(BundleStatusReason::LIFETIME_EXPIRED) ||
               (!fragment && (reason == static_cast<uint8_t>(BundleStatusReason::NO_KNOWN_ROUTE) ||
                              reason == static_cast<uint8_t>(BundleStatusReason::NO_TIMELY_CONTACT) ||
                              reason == static_cast<uint8_t>(BundleStatusReason::HOP_LIMIT_EXCEEDED) ||
                              reason == static_cast<uint8_t>(BundleStatusReason::TRAFFIC_PARED)));
    return assertion >= BundleStatusAssertion::RECEPTION && assertion <= BundleStatusAssertion::DELIVERY &&
           reason == static_cast<uint8_t>(BundleStatusReason::NO_ADDITIONAL_INFORMATION);
}

/**
 * @ingroup maritime_dtn
 *
 * Holds the parsed components of an IPN endpoint for validation and normalization.
 */
struct IpnEndpoint
{
    uint32_t allocator;
    uint32_t node;
    uint64_t service;

    bool isNull() const { return allocator == 0 && node == 0; }
    bool isLocal() const { return allocator == 0 && node == UINT32_MAX; }

    std::string toString() const
    {
        return "ipn:" + (allocator == 0 ? "" : std::to_string(allocator) + ".") +
            std::to_string(node) + "." + std::to_string(service);
    }
};

bool hasIpnScheme(std::string_view eid)
{
    return eid.size() >= 4 && (eid[0] == 'i' || eid[0] == 'I') &&
        (eid[1] == 'p' || eid[1] == 'P') && (eid[2] == 'n' || eid[2] == 'N') && eid[3] == ':';
}

std::optional<IpnEndpoint> parseIpn(std::string_view eid)
{
    const auto parseNumber = [](std::string_view token, auto& value) {
        if (token.empty() || (token.size() > 1 && token.front() == '0'))
            return false;
        const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
        return result.ec == std::errc{} && result.ptr == token.data() + token.size();
    };
    auto content = eid.substr(4);
    const auto serviceDot = content.rfind('.');
    if (serviceDot == std::string_view::npos)
        return std::nullopt;
    IpnEndpoint ipn{};
    if (!parseNumber(content.substr(serviceDot + 1), ipn.service))
        return std::nullopt;
    content = content.substr(0, serviceDot);
    const auto nodeDot = content.find('.');
    if (nodeDot != std::string_view::npos) {
        if (!parseNumber(content.substr(0, nodeDot), ipn.allocator))
            return std::nullopt;
        content.remove_prefix(nodeDot + 1);
    }
    if (!parseNumber(content, ipn.node) || ipn.isNull() || ipn.isLocal())
        return std::nullopt;
    return ipn;
}

bool validDtnEid(std::string_view eid, bool source)
{
    if (eid.size() > 127 || eid.substr(0, 6) != "dtn://")
        return false;
    const auto slash = eid.find('/', 6);
    if (slash == std::string_view::npos || slash == 6)
        return false;
    auto validComponent = [](std::string_view part) {
        return std::all_of(part.begin(), part.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        });
    };
    const auto service = eid.substr(slash + 1);
    return validComponent(eid.substr(6, slash - 6)) &&
           (source ? service.empty() : !service.empty() && validComponent(service));
}

bool validExpiry(uint64_t creation, uint64_t lifetime)
{
    return creation > 0 && lifetime < std::numeric_limits<uint64_t>::max() - creation;
}

size_t argumentBytes(uint64_t value)
{
    if (value < 24)
        return 0;
    if (value <= 0xff)
        return 1;
    if (value <= 0xffff)
        return 2;
    if (value <= 0xffffffff)
        return 4;
    return 8;
}

void appendHead(std::vector<uint8_t>& wire, uint8_t major, uint64_t value)
{
    const size_t width = argumentBytes(value);
    const unsigned argument = width == 0 ? value : width == 1 ? 24 : width == 2 ? 25 : width == 4 ? 26 : 27;
    wire.push_back(major << 5 | argument);
    for (size_t i = width; i > 0; --i)
        wire.push_back(value >> ((i - 1) * 8));
}

void appendEid(std::vector<uint8_t>& wire, std::string_view eid)
{
    if (hasIpnScheme(eid)) {
        const auto ipn = parseIpn(eid).value();
        wire.insert(wire.end(), {0x82, 2, static_cast<uint8_t>(ipn.allocator == 0 ? 0x82 : 0x83)});
        if (ipn.allocator != 0)
            appendHead(wire, 0, ipn.allocator);
        appendHead(wire, 0, ipn.node);
        appendHead(wire, 0, ipn.service);
        return;
    }
    const auto ssp = eid.substr(4);
    wire.insert(wire.end(), {0x82, 1});
    appendHead(wire, TEXT, ssp.size());
    wire.insert(wire.end(), ssp.begin(), ssp.end());
}

void appendCrc(std::vector<uint8_t>& wire, size_t blockStart)
{
    wire.insert(wire.end(), {0x44, 0, 0, 0, 0});
    const auto crc = crc32c(wire.data() + blockStart, wire.size() - blockStart);
    for (size_t i = 0; i < 4; ++i)
        wire[wire.size() - 4 + i] = crc >> (24 - i * 8);
}

void appendByteString(std::vector<uint8_t>& wire, const std::vector<uint8_t>& bytes)
{
    appendHead(wire, BYTES, bytes.size());
    wire.insert(wire.end(), bytes.begin(), bytes.end());
}

void appendPrimaryBlock(std::vector<uint8_t>& wire, const BundlePrimaryBlock& primary,
                        const std::optional<BundleDecodeResult::Fragment>& fragment, bool includeCrc)
{
    const auto start = wire.size();
    appendHead(wire, ARRAY, 8 + (fragment ? 2 : 0) + (includeCrc ? 1 : 0));
    wire.push_back(7);
    uint64_t flags = fragment ? IS_FRAGMENT : MUST_NOT_FRAGMENT;
    if (primary.administrative)
        flags |= IS_ADMINISTRATIVE;
    if (primary.requestDeliveryReport)
        flags |= REPORT_DELIVERY;
    if (primary.requestReceptionReport)
        flags |= REPORT_RECEPTION;
    if (primary.requestForwardingReport)
        flags |= REPORT_FORWARDING;
    if (primary.requestDeletionReport)
        flags |= REPORT_DELETION;
    if (primary.reportStatusTime)
        flags |= REPORT_STATUS_TIME;
    appendHead(wire, 0, flags);
    wire.push_back(includeCrc ? 2 : 0);
    appendEid(wire, primary.destination);
    appendEid(wire, primary.source);
    if (primary.reportTo == "dtn:none")
        wire.insert(wire.end(), {0x82, 1, 0});
    else
        appendEid(wire, primary.reportTo);
    wire.push_back(0x82);
    appendHead(wire, 0, primary.creationMs);
    appendHead(wire, 0, primary.sequence);
    appendHead(wire, 0, primary.lifetimeMs);
    if (fragment) {
        appendHead(wire, 0, fragment->offset);
        appendHead(wire, 0, fragment->totalAduLength);
    }
    if (includeCrc)
        appendCrc(wire, start);
}

std::vector<uint8_t> securityInput(const std::vector<uint8_t>& wire, size_t primaryEnd, bool encrypt)
{
    std::vector<uint8_t> input{SECURITY_SCOPE};
    input.insert(input.end(), wire.begin() + 1, wire.begin() + primaryEnd);
    input.insert(input.end(), {1, 1, 0, encrypt ? BCB : BIB, SECURITY_NUMBER, static_cast<uint8_t>(encrypt ? 1 : 0)});
    return input;
}

std::vector<uint8_t> primaryIntegrityInput(const std::vector<uint8_t>& wire, size_t primaryEnd)
{
    // The primary target skips the primary-copy and target-header scope fields.
    std::vector<uint8_t> input{SECURITY_SCOPE, BIB, SECURITY_NUMBER, 0};
    input.insert(input.end(), wire.begin() + 1, wire.begin() + primaryEnd);
    return input;
}

/**
 * @ingroup maritime_dtn
 *
 * Reads fields from the serialized bundle while tracking the current byte position.
 */
class BundleReader
{
  private:
    const std::vector<uint8_t>& wire;
    size_t cursor = 0;

    uint8_t readByte()
    {
        if (cursor == wire.size())
            throw BundleDecodeStatus::MALFORMED;
        return wire[cursor++];
    }

    uint64_t readHead(uint8_t major)
    {
        const auto initial = readByte();
        if (initial >> 5 != major)
            throw BundleDecodeStatus::MALFORMED;
        const unsigned argument = initial & 31;
        if (argument < 24)
            return argument;
        if (argument > 27)
            throw BundleDecodeStatus::MALFORMED;
        const size_t width = 1U << (argument - 24);
        uint64_t value = 0;
        for (size_t i = 0; i < width; ++i)
            value = (value << 8) | readByte();
        if (argumentBytes(value) != width)
            throw BundleDecodeStatus::MALFORMED;
        return value;
    }

    // Indefinite arrays are consumed structurally and marked outside the selected profile.
    std::optional<uint64_t> startArray()
    {
        if (cursor < wire.size() && wire[cursor] == INDEFINITE_ARRAY) {
            ++cursor;
            unsupported = true;
            return std::nullopt;
        }
        return readHead(ARRAY);
    }

    void finishArray(std::optional<uint64_t> count, uint64_t expected)
    {
        if (!count) {
            if (readByte() != BREAK)
                throw BundleDecodeStatus::MALFORMED;
        }
        else if (*count != expected)
            throw BundleDecodeStatus::MALFORMED;
    }

    size_t readString(uint8_t major)
    {
        const auto length = readHead(major);
        if (length > wire.size() - cursor)
            throw BundleDecodeStatus::MALFORMED;
        cursor += length;
        return length;
    }

    std::string readEid()
    {
        const auto count = startArray();
        const auto scheme = readHead(0);
        if (scheme == 2) {
            const auto innerCount = startArray();
            if (!innerCount)
                throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
            if (*innerCount != 2 && *innerCount != 3)
                throw BundleDecodeStatus::MALFORMED;
            const auto first = readHead(0);
            const auto allocator = *innerCount == 2 ? first >> 32 : first;
            const auto node = *innerCount == 2 ? first & UINT32_MAX : readHead(0);
            const auto service = readHead(0);
            finishArray(count, 2);
            if (allocator > UINT32_MAX || node > UINT32_MAX)
                throw BundleDecodeStatus::MALFORMED;
            const IpnEndpoint ipn{static_cast<uint32_t>(allocator), static_cast<uint32_t>(node), service};
            if (ipn.isLocal())
                throw BundleDecodeStatus::MALFORMED;
            return ipn.isNull() ? "dtn:none" : ipn.toString();
        }
        if (scheme != 1)
            throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
        std::string eid;
        if (cursor < wire.size() && wire[cursor] == 0) {
            ++cursor;
            eid = "dtn:none";
        }
        else {
            const auto length = readString(TEXT);
            if (length > 123)
                throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
            eid = "dtn:";
            eid.append(reinterpret_cast<const char *>(wire.data() + cursor - length), length);
        }
        finishArray(count, 2);
        return eid;
    }

    void finishBlock(std::optional<uint64_t> count, uint64_t fields, uint64_t crcType, size_t blockStart,
                     bool allowAbsentCrc, bool allowCrc16)
    {
        if (crcType > 2)
            throw BundleDecodeStatus::MALFORMED;
        if (crcType == 0) {
            finishArray(count, fields);
            unsupported |= !allowAbsentCrc;
            return;
        }
        const auto crcLength = readString(BYTES);
        const auto offset = cursor - crcLength;
        finishArray(count, fields + 1);
        if (crcLength != (crcType == 2 ? 4 : 2))
            throw BundleDecodeStatus::MALFORMED;
        if (crcType == 1 && !allowCrc16) {
            unvalidated = true;
            return;
        }
        uint32_t expected = 0;
        for (size_t i = 0; i < crcLength; ++i)
            expected = (expected << 8) | wire[offset + i];
        const uint8_t zeroes[4] = {};
        const auto suffix = wire.data() + offset + crcLength;
        const auto suffixLength = cursor - offset - crcLength;
        uint32_t actual;
        if (crcType == 1) {
            // X-25 uses the reflected CCITT polynomial with all-one initialization and final XOR.
            auto state = crc16_ccitt(wire.data() + blockStart, offset - blockStart, UINT16_MAX);
            state = crc16_ccitt(zeroes, crcLength, state);
            actual = crc16_ccitt(suffix, suffixLength, state) ^ UINT16_MAX;
        }
        else {
            auto state = crc32c(wire.data() + blockStart, offset - blockStart);
            state = crc32c(zeroes, crcLength, state);
            actual = crc32c(suffix, suffixLength, state);
        }
        if (actual != expected)
            throw BundleDecodeStatus::BAD_CRC;
    }

    BundleStatusReport readStatusReport()
    {
        const auto record = startArray();
        if (readHead(0) != 1)
            throw BundleDecodeStatus::UNSUPPORTED;
        const auto fields = startArray();
        if (fields && *fields != 4 && *fields != 6)
            throw BundleDecodeStatus::MALFORMED;
        const auto information = startArray();
        std::optional<uint64_t> statusTime;
        std::optional<size_t> assertion;
        bool multipleAssertions = false;
        for (size_t i = 0; i < 4; ++i) {
            const auto item = startArray();
            const auto boolean = readByte();
            if (boolean != 0xf4 && boolean != 0xf5)
                throw BundleDecodeStatus::MALFORMED;
            const bool asserted = boolean == 0xf5;
            if (asserted) {
                multipleAssertions |= assertion.has_value();
                assertion = i;
            }
            const bool hasTime = asserted && (item ? *item == 2 : cursor < wire.size() && wire[cursor] != BREAK);
            if (hasTime)
                statusTime = readHead(0);
            finishArray(item, hasTime ? 2 : 1);
        }
        finishArray(information, 4);
        const auto reason = readHead(0);
        const auto source = readEid();
        const auto timestamp = startArray();
        const auto creation = readHead(0);
        const auto sequence = readHead(0);
        finishArray(timestamp, 2);
        std::optional<BundleFragmentExtent> fragmentExtent;
        if (fields ? *fields == 6 : cursor < wire.size() && wire[cursor] != BREAK) {
            const auto offset = readHead(0);
            const auto length = readHead(0);
            if (!length || length > UINT64_MAX - offset)
                throw BundleDecodeStatus::MALFORMED;
            fragmentExtent.emplace(offset, length);
        }
        finishArray(fields, fragmentExtent ? 6 : 4);
        finishArray(record, 2);
        if (cursor != wire.size())
            throw BundleDecodeStatus::MALFORMED;
        if (multipleAssertions || !assertion || (fragmentExtent && *assertion == static_cast<size_t>(BundleStatusAssertion::DELIVERY)) ||
            !validStatusReason(static_cast<BundleStatusAssertion>(*assertion), reason, fragmentExtent.has_value()) ||
            !BundleEncoding::isSupportedSource(source))
            throw BundleDecodeStatus::UNSUPPORTED;
        return {source, creation, sequence, statusTime, static_cast<BundleStatusAssertion>(*assertion), fragmentExtent,
                static_cast<BundleStatusReason>(reason)};
    }

    bool unsupported = false;
    bool unvalidated = false;

    struct SecurityBlock
    {
        std::string source;
        std::vector<uint8_t> iv;
        std::vector<uint8_t> result;
        std::vector<uint8_t> primaryResult;
    };

    void expectUnsigned(uint64_t expected)
    {
        if (readHead(0) != expected)
            throw BundleDecodeStatus::UNSUPPORTED;
    }

    void expectArray(uint64_t expected)
    {
        if (startArray() != expected)
            throw BundleDecodeStatus::UNSUPPORTED;
    }

    std::vector<uint8_t> readFixedBytes(size_t expected)
    {
        const auto length = readString(BYTES);
        if (length != expected)
            throw BundleDecodeStatus::MALFORMED;
        return {wire.begin() + cursor - length, wire.begin() + cursor};
    }

    SecurityBlock readSecurity(bool encrypt, bool protectPrimary)
    {
        SecurityBlock block;
        expectArray(protectPrimary ? 2 : 1);
        const auto firstTarget = readHead(0);
        if (protectPrimary) {
            if (firstTarget > 1)
                throw BundleDecodeStatus::UNSUPPORTED;
            expectUnsigned(1 - firstTarget);
        }
        else if (firstTarget != 1)
            throw BundleDecodeStatus::UNSUPPORTED;
        expectUnsigned(encrypt ? 2 : 1);
        expectUnsigned(1); // Context parameters present.
        block.source = readEid();
        expectArray(encrypt ? 3 : 2);
        expectArray(2);
        expectUnsigned(1);
        if (encrypt) {
            block.iv = readFixedBytes(12);
            expectArray(2);
            expectUnsigned(2);
            expectUnsigned(1); // AES-128.
        }
        else
            expectUnsigned(6); // HMAC-SHA-384.
        expectArray(2);
        expectUnsigned(encrypt ? 4 : 3);
        expectUnsigned(SECURITY_SCOPE);
        expectArray(protectPrimary ? 2 : 1);
        const auto readResult = [&]() {
            expectArray(1);
            expectArray(2);
            expectUnsigned(1);
            return readFixedBytes(encrypt ? 16 : 48);
        };
        if (firstTarget == 0)
            block.primaryResult = readResult();
        block.result = readResult();
        if (protectPrimary && firstTarget == 1)
            block.primaryResult = readResult();
        if (cursor != wire.size() || unsupported || unvalidated)
            throw BundleDecodeStatus::MALFORMED;
        return block;
    }

  public:
    explicit BundleReader(const std::vector<uint8_t>& wire) : wire(wire) {}

    BundleDecodeResult decode(uint64_t nowMs, bool supportFragments, const IBundleSecurity *security = nullptr,
                              std::vector<uint8_t> *plaintext = nullptr, bool waypoint = false,
                              bool allowWaypointHopCount = false)
    {
        BundleDecodeResult result;
        if (readByte() != INDEFINITE_ARRAY)
            throw BundleDecodeStatus::MALFORMED;
        const auto primaryStart = cursor;
        const auto primaryCount = startArray();
        if (readHead(0) != 7)
            throw BundleDecodeStatus::MALFORMED;
        const auto flags = result.rawPrimaryFlags = readHead(0);
        const auto primaryCrcType = readHead(0);
        const bool protectedInput = security || waypoint;
        const bool encrypt = security && security->encryptsPayload();
        const bool protectPrimary = waypoint || (security && security->protectsPrimary());
        if (encrypt && protectPrimary)
            throw BundleDecodeStatus::UNSUPPORTED;
        auto& primary = result.primary;
        primary.destination = readEid();
        primary.source = readEid();
        primary.reportTo = readEid();
        const auto timestampCount = startArray();
        primary.creationMs = readHead(0);
        primary.sequence = readHead(0);
        finishArray(timestampCount, 2);
        primary.lifetimeMs = readHead(0);
        const bool fragment = flags & 1;
        const bool administrative = primary.administrative = flags & IS_ADMINISTRATIVE;
        const bool plainWholeData = !protectedInput && !fragment && !administrative;
        primary.requestDeliveryReport = flags & REPORT_DELIVERY;
        primary.requestReceptionReport = flags & REPORT_RECEPTION;
        primary.requestForwardingReport = flags & REPORT_FORWARDING;
        primary.requestDeletionReport = flags & REPORT_DELETION;
        primary.reportStatusTime = flags & REPORT_STATUS_TIME;
        const bool anonymous = primary.source == "dtn:none";
        if (fragment) {
            result.fragment = BundleDecodeResult::Fragment{readHead(0), readHead(0)};
            unvalidated |= !supportFragments || primaryCrcType != 2;
        }
        finishBlock(primaryCount, fragment ? 10 : 8, primaryCrcType, primaryStart, protectPrimary, plainWholeData);
        result.primaryEnd = cursor;
        if (((administrative || anonymous) && (flags & REPORT_REQUESTS)) ||
            (anonymous && !(flags & MUST_NOT_FRAGMENT)))
            throw BundleDecodeStatus::MALFORMED;
        const bool validDestination = administrative ? BundleEncoding::normalizeAdministrativeEndpoint(primary.destination).has_value() :
            BundleEncoding::isSupportedDestination(primary.destination);
        if (!validDestination || !BundleEncoding::isSupportedSource(primary.source))
            unvalidated = true;
        if (primary.requestsStatusReport()) {
            if ((fragment && primary.requestDeliveryReport) ||
                !BundleEncoding::normalizeAdministrativeEndpoint(primary.reportTo) ||
                !BundleEncoding::isSameNode(primary.reportTo, primary.source))
                unsupported = true;
        }
        else if (primary.reportTo != "dtn:none" || primary.reportStatusTime)
            unsupported = true;
        if (administrative && (fragment || !(flags & MUST_NOT_FRAGMENT)))
            unsupported = true;
        auto unsupportedFlags = UNSUPPORTED_PRIMARY_FLAGS & ~(REPORT_REQUESTS | REPORT_STATUS_TIME | IS_ADMINISTRATIVE);
        if (supportFragments)
            unsupportedFlags &= ~static_cast<uint64_t>(IS_FRAGMENT);
        if (flags & unsupportedFlags)
            unsupported = true;
        std::set<uint64_t> blockNumbers;
        bool seenPayload = false;
        bool seenBib = false;
        std::optional<SecurityBlock> protection;
        size_t payloadDataField = 0;
        size_t payloadDataEnd = 0;
        while (cursor < wire.size() && wire[cursor] != BREAK) {
            if (seenPayload)
                throw BundleDecodeStatus::MALFORMED;
            const auto blockStart = cursor;
            const auto count = startArray();
            const auto type = readHead(0);
            const auto number = readHead(0);
            if (number == 0 || (number == 1) != (type == 1) || !blockNumbers.insert(number).second)
                throw BundleDecodeStatus::MALFORMED;
            const auto blockFlags = readHead(0);
            if ((administrative || anonymous) && (blockFlags & 2))
                throw BundleDecodeStatus::MALFORMED;
            const auto unsupportedFlags = type == 6 || type == 10 ? UNSUPPORTED_CANONICAL_FLAGS & ~REMOVE_IF_UNPROCESSED :
                security && type == BCB ? UNSUPPORTED_CANONICAL_FLAGS & ~1ULL :
                UNSUPPORTED_CANONICAL_FLAGS;
            if (blockFlags & unsupportedFlags)
                unsupported = true;
            const auto crcType = readHead(0);
            if (cursor < wire.size() && wire[cursor] == 0xd8) {
                if (readHead(6) != 24)
                    throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
                unvalidated = true;
            }
            const auto dataField = cursor;
            const auto length = readString(BYTES);
            if (type == 1) {
                result.payloadBlockStart = blockStart;
                payloadDataField = dataField;
                payloadDataEnd = cursor;
                result.rawPayloadFlags = blockFlags;
                result.payloadOffset = cursor - length;
                result.payloadLength = length;
                seenPayload = true;
                unvalidated |= fragment && crcType != 2;
                if (protectedInput && (blockFlags || crcType != (encrypt || protectPrimary ? 0 : 2)))
                    unsupported = true;
            }
            else if (type == 6 && plainWholeData) {
                if (result.previousNodeBlock || length == 0)
                    throw BundleDecodeStatus::MALFORMED;
                const auto dataEnd = cursor;
                cursor -= length;
                auto node = BundleEncoding::normalizeAdministrativeEndpoint(readEid());
                if (cursor != dataEnd)
                    throw BundleDecodeStatus::MALFORMED;
                unvalidated |= !node || crcType != 2;
                result.previousNodeBlock = BundleDecodeResult::PreviousNodeBlock{
                    node.value_or(std::string{}), number, blockStart, 0};
            }
            else if (type == 7) {
                if (result.ageBlock)
                    throw BundleDecodeStatus::MALFORMED;
                const auto dataEnd = cursor;
                cursor -= length;
                const auto age = readHead(0);
                if (cursor != dataEnd)
                    throw BundleDecodeStatus::MALFORMED;
                result.ageBlock = BundleDecodeResult::AgeBlock{age, blockStart, dataField, 0};
                if (crcType != 2)
                    unvalidated = true;
            }
            else if (type == 10) {
                if (result.hopCountBlock)
                    throw BundleDecodeStatus::MALFORMED;
                const auto dataEnd = cursor;
                cursor -= length;
                const auto fields = startArray();
                const auto limit = readHead(0);
                const auto count = readHead(0);
                finishArray(fields, 2);
                if (cursor != dataEnd || limit < 1 || limit > 255)
                    throw BundleDecodeStatus::MALFORMED;
                result.hopCountBlock = BundleDecodeResult::HopCountBlock{limit, count, blockStart, dataField, 0};
                unvalidated |= crcType != 2;
            }
            else if (protectedInput && type == (encrypt ? BCB : BIB)) {
                if (protection || number != SECURITY_NUMBER || crcType != 2 || blockFlags != (encrypt ? 1 : 0))
                    throw BundleDecodeStatus::UNSUPPORTED;
                const std::vector<uint8_t> bytes(wire.begin() + cursor - length, wire.begin() + cursor);
                protection = BundleReader(bytes).readSecurity(encrypt, protectPrimary);
            }
            else {
                seenBib |= type == 11;
                unvalidated = true;
            }
            finishBlock(count, 5, crcType, blockStart, (encrypt || protectPrimary) && type == 1, type == 1 && plainWholeData);
            if (type == 6 && result.previousNodeBlock)
                result.previousNodeBlock->end = cursor;
            else if (type == 7)
                result.ageBlock->end = cursor;
            else if (type == 10)
                result.hopCountBlock->end = cursor;
        }
        if (readByte() != BREAK || cursor != wire.size() || !seenPayload ||
            (primaryCrcType == 0 && !seenBib && !(protectPrimary && protection)) ||
            (primary.creationMs == 0 && !result.ageBlock))
            throw BundleDecodeStatus::MALFORMED;
        if (fragment && supportFragments) {
            const auto [offset, total] = *result.fragment;
            if ((flags & MUST_NOT_FRAGMENT) || offset > total || result.payloadLength > total - offset)
                throw BundleDecodeStatus::MALFORMED;
            unsupported |= result.payloadLength == 0;
            unvalidated |= result.ageBlock.has_value() || result.hopCountBlock.has_value();
        }
        if (unvalidated)
            throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
        if (unsupported)
            throw BundleDecodeStatus::UNSUPPORTED;
        while (blockNumbers.count(result.firstUnusedBlockNumber))
            ++result.firstUnusedBlockNumber;
        if (protectedInput) {
            if (!protection || administrative || fragment || flags != MUST_NOT_FRAGMENT || primaryCrcType != (protectPrimary ? 0 : 2) ||
                result.ageBlock || protection->source != primary.source ||
                (waypoint && !result.hopCountBlock) ||
                (result.hopCountBlock && (!(waypoint || (allowWaypointHopCount && protectPrimary && !encrypt)) ||
                                           result.hopCountBlock->count > result.hopCountBlock->limit)))
                throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
        }
        if (security) {
            if (primary.source != security->getPeerNode() ||
                !BundleEncoding::isSameNode(primary.destination, security->getLocalNode()))
                throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
            auto input = securityInput(wire, result.primaryEnd, encrypt);
            const auto begin = wire.begin() + result.payloadOffset;
            if (encrypt) {
                const std::vector<uint8_t> ciphertext(begin, begin + result.payloadLength);
                auto decodedPayload = security->decrypt(ciphertext, input, protection->iv, protection->result);
                if (!decodedPayload)
                    throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
                *plaintext = std::move(*decodedPayload);
            }
            else {
                input.insert(input.end(), wire.begin() + payloadDataField, wire.begin() + payloadDataEnd);
                const bool validPrimary = !protectPrimary ||
                    security->verify(primaryIntegrityInput(wire, result.primaryEnd), protection->primaryResult);
                const bool validPayload = security->verify(input, protection->result);
                if (!validPrimary || !validPayload)
                    throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
                plaintext->assign(begin, begin + result.payloadLength);
            }
        }
        if (administrative) {
            const auto start = wire.begin() + result.payloadOffset;
            const std::vector<uint8_t> payload(start, start + result.payloadLength);
            result.statusReport = BundleReader(payload).readStatusReport();
        }
        if (primary.creationMs != 0) {
            if (!validExpiry(primary.creationMs, primary.lifetimeMs) || primary.creationMs > nowMs)
                throw BundleDecodeStatus::INVALID_TIME;
            result.expiryMs = primary.creationMs + primary.lifetimeMs + 1;
            if (nowMs >= result.expiryMs)
                throw BundleDecodeStatus::EXPIRED;
        }
        else {
            if (result.ageBlock->valueMs > primary.lifetimeMs)
                throw BundleDecodeStatus::EXPIRED;
            const auto remaining = primary.lifetimeMs - result.ageBlock->valueMs;
            if (remaining >= UINT64_MAX - nowMs)
                throw BundleDecodeStatus::INVALID_TIME;
            result.expiryMs = nowMs + remaining + 1;
        }
        result.status = BundleDecodeStatus::ACCEPTED;
        return result;
    }
};

} // namespace

bool BundleEncoding::isSupportedSource(const std::string& eid)
{
    return hasIpnScheme(eid) ? parseIpn(eid).has_value() : validDtnEid(eid, true);
}

bool BundleEncoding::isSupportedDestination(const std::string& eid)
{
    return hasIpnScheme(eid) ? parseIpn(eid).has_value() : validDtnEid(eid, false);
}

std::optional<std::string> BundleEncoding::normalizeEndpoint(const std::string& eid, bool source)
{
    if (hasIpnScheme(eid)) {
        const auto ipn = parseIpn(eid);
        return ipn ? std::optional(ipn->toString()) : std::nullopt;
    }
    return validDtnEid(eid, source) ? std::optional(eid) : std::nullopt;
}

std::optional<std::string> BundleEncoding::normalizeAdministrativeEndpoint(const std::string& eid)
{
    if (hasIpnScheme(eid)) {
        const auto ipn = parseIpn(eid);
        return ipn && ipn->service == 0 ? std::optional(ipn->toString()) : std::nullopt;
    }
    return validDtnEid(eid, true) ? std::optional(eid) : std::nullopt;
}

std::vector<uint8_t> BundleEncoding::encodeStatusReport(const BundleStatusReport& report)
{
    if (!isSupportedSource(report.subjectSource))
        throw std::invalid_argument("Invalid status report subject");
    const auto reason = report.reason.value_or(report.assertion == BundleStatusAssertion::DELETION ?
        BundleStatusReason::LIFETIME_EXPIRED : BundleStatusReason::NO_ADDITIONAL_INFORMATION);
    if (!validStatusReason(report.assertion, static_cast<uint8_t>(reason), report.fragmentExtent.has_value()))
        throw std::invalid_argument("Unsupported status report reason");
    if (report.fragmentExtent) {
        const auto [offset, length] = *report.fragmentExtent;
        if (!length || length > UINT64_MAX - offset ||
            (report.assertion != BundleStatusAssertion::RECEPTION && report.assertion != BundleStatusAssertion::FORWARDING &&
             report.assertion != BundleStatusAssertion::DELETION))
            throw std::invalid_argument("Invalid fragment status report");
    }
    // Administrative record type 1, followed by reception, forwarding, delivery and deletion assertions.
    std::vector<uint8_t> payload{0x82, 1, static_cast<uint8_t>(report.fragmentExtent ? 0x86 : 0x84), 0x84};
    for (int i = 0; i < 4; ++i) {
        const bool asserted = i == static_cast<int>(report.assertion);
        payload.push_back(asserted && report.statusTimeMs ? 0x82 : 0x81);
        payload.push_back(asserted ? 0xf5 : 0xf4);
        if (asserted && report.statusTimeMs)
            appendHead(payload, 0, *report.statusTimeMs);
    }
    payload.push_back(static_cast<uint8_t>(reason));
    appendEid(payload, report.subjectSource);
    payload.push_back(0x82);
    appendHead(payload, 0, report.subjectCreationMs);
    appendHead(payload, 0, report.subjectSequence);
    if (report.fragmentExtent) {
        appendHead(payload, 0, report.fragmentExtent->first);
        appendHead(payload, 0, report.fragmentExtent->second);
    }
    return payload;
}

bool BundleEncoding::canRefragment(const BundleDecodeResult& decoded)
{
    return decoded.fragment && !(decoded.rawPrimaryFlags & ~REFRAGMENTABLE_FLAGS) && decoded.rawPayloadFlags == 0;
}

bool BundleEncoding::isSameNode(const std::string& first, const std::string& second)
{
    // Both arguments are normalized source or destination EIDs.
    const auto nodePrefix = [](std::string_view eid) {
        const auto separator = eid.substr(0, 4) == "ipn:" ? eid.rfind('.') : eid.find('/', 6);
        return eid.substr(0, separator);
    };
    return nodePrefix(first) == nodePrefix(second);
}

size_t BundleEncoding::getEncodedSize(const BundlePrimaryBlock& primary, size_t payloadLength,
                                      std::optional<BundleDecodeResult::Fragment> fragment)
{
    const bool validDestination = primary.administrative ? normalizeAdministrativeEndpoint(primary.destination).has_value() :
        isSupportedDestination(primary.destination);
    const bool reportOptionsValid = primary.requestsStatusReport() ?
        (!fragment || !primary.requestDeliveryReport) &&
            !primary.administrative && normalizeAdministrativeEndpoint(primary.reportTo) &&
            isSameNode(primary.reportTo, primary.source) :
        primary.reportTo == "dtn:none" && !primary.reportStatusTime;
    if (!validDestination || !isSupportedSource(primary.source) || !reportOptionsValid ||
        (primary.administrative && fragment) || !validExpiry(primary.creationMs, primary.lifetimeMs))
        throw std::invalid_argument("Invalid DTN primary block");
    if (payloadLength > MAX_BUNDLE_BYTES)
        throw std::length_error("DTN payload exceeds UDP envelope");
    const auto eidSize = [](std::string_view eid) {
        if (hasIpnScheme(eid)) {
            const auto ipn = parseIpn(eid).value();
            return 5 + argumentBytes(ipn.node) + argumentBytes(ipn.service) +
                (ipn.allocator == 0 ? 0 : 1 + argumentBytes(ipn.allocator));
        }
        const auto length = eid.size() - 4;
        return 3 + argumentBytes(length) + length;
    };
    // Outer array marker and break, primary fixed fields, 2 EIDs, timestamp, lifetime, two CRCs and payload header.
    size_t fragmentFields = 0;
    if (fragment) {
        const auto [offset, total] = *fragment;
        if (offset > total || !payloadLength || payloadLength > total - offset)
            throw std::invalid_argument("Invalid DTN fragment extent");
        fragmentFields = argumentBytes(offset) + argumentBytes(total) + 2;
    }
    const size_t reportFields = primary.reportTo == "dtn:none" ? 0 : eidSize(primary.reportTo) - 3;
    const uint64_t reportFlags = (primary.requestDeliveryReport ? REPORT_DELIVERY : 0) |
                                 (primary.requestReceptionReport ? REPORT_RECEPTION : 0) |
                                 (primary.requestForwardingReport ? REPORT_FORWARDING : 0) |
                                 (primary.requestDeletionReport ? REPORT_DELETION : 0);
    const size_t flagsWidth = reportFlags ? argumentBytes(reportFlags) : 0;
    const auto size = 29 + fragmentFields + reportFields + flagsWidth + eidSize(primary.destination) + eidSize(primary.source) +
                      argumentBytes(primary.creationMs) + argumentBytes(primary.sequence) +
                      argumentBytes(primary.lifetimeMs) + argumentBytes(payloadLength) + payloadLength;
    if (size > MAX_BUNDLE_BYTES)
        throw std::length_error("DTN bundle exceeds UDP envelope");
    return size;
}

std::vector<uint8_t> BundleEncoding::encode(const BundlePrimaryBlock& primary, const std::vector<uint8_t>& payload,
                                            std::optional<BundleDecodeResult::Fragment> fragment)
{
    std::vector<uint8_t> wire;
    wire.reserve(getEncodedSize(primary, payload.size(), fragment));
    wire.push_back(INDEFINITE_ARRAY);
    appendPrimaryBlock(wire, primary, fragment, true);
    const auto blockStart = wire.size();
    wire.insert(wire.end(), {0x86, 1, 1, 0, 2});
    appendHead(wire, BYTES, payload.size());
    wire.insert(wire.end(), payload.begin(), payload.end());
    appendCrc(wire, blockStart);
    wire.push_back(BREAK);
    return wire;
}

std::optional<std::vector<uint8_t>> BundleEncoding::advanceAge(const std::vector<uint8_t>& wire,
                                                               const BundleDecodeResult::AgeBlock& age, uint64_t residenceMs)
{
    return advanceForwardingExtensions(wire, age, residenceMs, std::nullopt);
}

std::optional<std::vector<uint8_t>> BundleEncoding::advanceForwardingExtensions(
    const std::vector<uint8_t>& wire, const std::optional<BundleDecodeResult::AgeBlock>& age,
    uint64_t residenceMs, const std::optional<BundleDecodeResult::HopCountBlock>& hop,
    const std::optional<BundleDecodeResult::PreviousNodeBlock>& previousNode)
{
    if ((age && residenceMs > UINT64_MAX - age->valueMs) || (hop && hop->count >= hop->limit))
        return std::nullopt;

    struct Rewrite
    {
        size_t start;
        size_t end;
        std::vector<uint8_t> block;
    };
    std::vector<Rewrite> rewrites;
    const auto replaceBlock = [&](const auto& range, const std::vector<uint8_t>& bytes) {
        std::vector<uint8_t> block(wire.begin() + range.start, wire.begin() + range.dataField);
        appendByteString(block, bytes);
        appendCrc(block, 0);
        rewrites.push_back({range.start, range.end, std::move(block)});
    };
    if (age) {
        std::vector<uint8_t> bytes;
        appendHead(bytes, 0, age->valueMs + residenceMs);
        replaceBlock(*age, bytes);
    }
    if (hop) {
        std::vector<uint8_t> bytes{0x82};
        appendHead(bytes, 0, hop->limit);
        appendHead(bytes, 0, hop->count + 1);
        replaceBlock(*hop, bytes);
    }
    if (previousNode) {
        std::vector<uint8_t> block;
        if (!previousNode->nodeEid.empty()) {
            std::vector<uint8_t> node;
            appendEid(node, previousNode->nodeEid);
            block = {0x86, 6};
            appendHead(block, 0, previousNode->number);
            block.insert(block.end(), {0, 2});
            appendByteString(block, node);
            appendCrc(block, 0);
        }
        rewrites.push_back({previousNode->start, previousNode->end, std::move(block)});
    }
    // At a shared offset, insert a new block before replacing the ingress block.
    std::sort(rewrites.begin(), rewrites.end(), [](const auto& first, const auto& second) {
        return std::tie(first.start, first.end) < std::tie(second.start, second.end);
    });
    std::vector<uint8_t> updated;
    updated.reserve(wire.size());
    size_t cursor = 0;
    for (const auto& rewrite : rewrites) {
        updated.insert(updated.end(), wire.begin() + cursor, wire.begin() + rewrite.start);
        updated.insert(updated.end(), rewrite.block.begin(), rewrite.block.end());
        cursor = rewrite.end;
    }
    updated.insert(updated.end(), wire.begin() + cursor, wire.end());
    return updated;
}

BundleDecodeResult BundleEncoding::decode(const std::vector<uint8_t>& wire, uint64_t nowMs, size_t maxBytes, bool supportFragments)
{
    BundleDecodeResult result;
    if (wire.size() > std::min(maxBytes, MAX_BUNDLE_BYTES))
        result.status = BundleDecodeStatus::OVERSIZE;
    else {
        try {
            return BundleReader(wire).decode(nowMs, supportFragments);
        }
        catch (BundleDecodeStatus error) {
            result.status = error;
        }
    }
    return result;
}

BundleDecodeResult BundleEncoding::decodeProtectedWaypoint(const std::vector<uint8_t>& wire, uint64_t nowMs)
{
    BundleDecodeResult result;
    if (wire.size() > MAX_BUNDLE_BYTES)
        result.status = BundleDecodeStatus::OVERSIZE;
    else {
        try {
            return BundleReader(wire).decode(nowMs, false, nullptr, nullptr, true);
        }
        catch (BundleDecodeStatus error) {
            result.status = error;
        }
    }
    return result;
}

std::optional<std::vector<uint8_t>> BundleEncoding::openProtected(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                                const IBundleSecurity& security)
{
    return openProtected(wire, nowMs, security, false);
}

std::optional<std::vector<uint8_t>> BundleEncoding::openProtected(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                                const IBundleSecurity& security, bool allowWaypointHopCount)
{
    if (wire.size() > MAX_BUNDLE_BYTES)
        return std::nullopt;
    try {
        std::vector<uint8_t> payload;
        const auto decoded = BundleReader(wire).decode(nowMs, false, &security, &payload, false, allowWaypointHopCount);
        return encode(decoded.primary, payload);
    }
    catch (BundleDecodeStatus) {
        return std::nullopt;
    }
    catch (const std::length_error&) {
        return std::nullopt;
    }
}

std::optional<std::vector<uint8_t>> BundleEncoding::protect(const std::vector<uint8_t>& wire, uint64_t nowMs,
                                                          IBundleSecurity& security)
{
    const auto record = decode(wire, nowMs);
    if (record.status != BundleDecodeStatus::ACCEPTED || record.payloadBlockStart != record.primaryEnd ||
        record.rawPrimaryFlags != MUST_NOT_FRAGMENT || record.rawPayloadFlags ||
        record.primary.source != security.getLocalNode() || !isSameNode(record.primary.destination, security.getPeerNode()))
        return std::nullopt;
    const bool encrypt = security.encryptsPayload();
    const bool protectPrimary = security.protectsPrimary();
    if (encrypt && protectPrimary)
        return std::nullopt;
    std::vector<uint8_t> output;
    if (protectPrimary) {
        output.push_back(INDEFINITE_ARRAY);
        appendPrimaryBlock(output, record.primary, std::nullopt, false);
    }
    else
        output.assign(wire.begin(), wire.begin() + record.primaryEnd);
    const auto primaryEnd = output.size();
    auto input = securityInput(output, primaryEnd, encrypt);
    const auto begin = wire.begin() + record.payloadOffset;
    std::vector<uint8_t> payload(begin, begin + record.payloadLength);
    std::vector<uint8_t> iv, result;
    if (encrypt) {
        iv = security.nextIv();
        payload = security.encrypt(payload, input, iv, result);
    }
    else {
        appendByteString(input, payload);
        result = security.sign(input);
    }
    std::vector<uint8_t> asb{static_cast<uint8_t>(protectPrimary ? 0x82 : 0x81)};
    if (protectPrimary)
        asb.push_back(0);
    asb.insert(asb.end(), {1, static_cast<uint8_t>(encrypt ? 2 : 1), 1});
    appendEid(asb, record.primary.source);
    if (encrypt) {
        asb.insert(asb.end(), {0x83, 0x82, 1});
        appendByteString(asb, iv);
        asb.insert(asb.end(), {0x82, 2, 1, 0x82, 4, SECURITY_SCOPE});
    }
    else
        asb.insert(asb.end(), {0x82, 0x82, 1, 6, 0x82, 3, SECURITY_SCOPE});
    asb.push_back(protectPrimary ? 0x82 : 0x81);
    const auto appendResult = [&](const std::vector<uint8_t>& tag) {
        asb.insert(asb.end(), {0x81, 0x82, 1});
        appendByteString(asb, tag);
    };
    if (protectPrimary)
        appendResult(security.sign(primaryIntegrityInput(output, primaryEnd)));
    appendResult(result);

    output.insert(output.end(), {0x86, encrypt ? BCB : BIB, SECURITY_NUMBER, static_cast<uint8_t>(encrypt ? 1 : 0), 2});
    appendByteString(output, asb);
    appendCrc(output, primaryEnd);
    if (encrypt || protectPrimary) {
        output.insert(output.end(), {0x85, 1, 1, 0, 0});
        appendByteString(output, payload);
        output.push_back(BREAK);
    }
    else
        output.insert(output.end(), wire.begin() + record.payloadBlockStart, wire.end());
    if (output.size() > MAX_BUNDLE_BYTES)
        return std::nullopt;
    return output;
}

} // namespace inet::dtn
