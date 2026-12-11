//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/dtn/BundleEncoding.h"

#include <algorithm>
#include <limits>
#include <optional>
#include <set>
#include <stdexcept>
#include <string_view>

#include "inet/common/checksum/Checksum.h"

namespace inet::dtn {

namespace {

constexpr uint8_t ARRAY = 4;
constexpr uint8_t BYTES = 2;
constexpr uint8_t TEXT = 3;
constexpr uint8_t BREAK = 0xff;
constexpr uint8_t INDEFINITE_ARRAY = 0x9f;
constexpr uint64_t MUST_NOT_FRAGMENT = 4;
constexpr uint64_t REPORT_REQUESTS = 0x74000;
constexpr uint64_t UNSUPPORTED_PRIMARY_FLAGS = 0x74063;
constexpr uint64_t UNSUPPORTED_CANONICAL_FLAGS = 0x17;

bool validEid(std::string_view eid, bool source)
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

    void finishBlock(std::optional<uint64_t> count, uint64_t fields, uint64_t crcType, size_t blockStart)
    {
        if (crcType > 2)
            throw BundleDecodeStatus::MALFORMED;
        if (crcType == 0) {
            finishArray(count, fields);
            unsupported = true;
            return;
        }
        const auto crcLength = readString(BYTES);
        const auto offset = cursor - crcLength;
        finishArray(count, fields + 1);
        if (crcLength != (crcType == 2 ? 4 : 2))
            throw BundleDecodeStatus::MALFORMED;
        if (crcType == 1) {
            unvalidated = true;
            return;
        }
        uint32_t expected = 0;
        for (size_t i = 0; i < crcLength; ++i)
            expected = (expected << 8) | wire[offset + i];
        const uint8_t zeroes[4] = {};
        auto actual = crc32c(wire.data() + blockStart, offset - blockStart);
        actual = crc32c(zeroes, sizeof(zeroes), actual);
        actual = crc32c(wire.data() + offset + crcLength, cursor - offset - crcLength, actual);
        if (actual != expected)
            throw BundleDecodeStatus::BAD_CRC;
    }

    bool unsupported = false;
    bool unvalidated = false;

  public:
    explicit BundleReader(const std::vector<uint8_t>& wire) : wire(wire) {}

    BundleDecodeResult decode(uint64_t nowMs)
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
        auto& primary = result.primary;
        primary.destination = readEid();
        primary.source = readEid();
        const auto reportTo = readEid();
        const auto timestampCount = startArray();
        primary.creationMs = readHead(0);
        primary.sequence = readHead(0);
        finishArray(timestampCount, 2);
        primary.lifetimeMs = readHead(0);
        const bool fragment = flags & 1;
        const bool administrative = flags & 2;
        const bool anonymous = primary.source == "dtn:none";
        if (fragment) {
            readHead(0);
            readHead(0);
            unvalidated = true;
        }
        finishBlock(primaryCount, fragment ? 10 : 8, primaryCrcType, primaryStart);
        if (((administrative || anonymous) && (flags & REPORT_REQUESTS)) ||
            (anonymous && !(flags & MUST_NOT_FRAGMENT)))
            throw BundleDecodeStatus::MALFORMED;
        if (!validEid(primary.destination, false) || !validEid(primary.source, true) ||
            reportTo != "dtn:none" || administrative)
            unvalidated = true;
        if (flags & UNSUPPORTED_PRIMARY_FLAGS)
            unsupported = true;
        std::set<uint64_t> blockNumbers;
        bool seenPayload = false;
        bool seenAge = false;
        bool seenBib = false;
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
            if (blockFlags & UNSUPPORTED_CANONICAL_FLAGS)
                unsupported = true;
            const auto crcType = readHead(0);
            if (cursor < wire.size() && wire[cursor] == 0xd8) {
                if (readHead(6) != 24)
                    throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
                unvalidated = true;
            }
            const auto length = readString(BYTES);
            if (type == 1) {
                result.rawPayloadFlags = blockFlags;
                result.payloadOffset = cursor - length;
                result.payloadLength = length;
                seenPayload = true;
            }
            else {
                seenAge |= type == 7;
                seenBib |= type == 11;
                unvalidated = true;
            }
            finishBlock(count, 5, crcType, blockStart);
        }
        if (readByte() != BREAK || cursor != wire.size() || !seenPayload ||
            (primaryCrcType == 0 && !seenBib) || (primary.creationMs == 0 && !seenAge))
            throw BundleDecodeStatus::MALFORMED;
        if (unvalidated)
            throw BundleDecodeStatus::UNSUPPORTED_UNVALIDATED;
        if (unsupported)
            throw BundleDecodeStatus::UNSUPPORTED;
        if (!validExpiry(primary.creationMs, primary.lifetimeMs) || primary.creationMs > nowMs)
            throw BundleDecodeStatus::INVALID_TIME;
        if (nowMs - primary.creationMs > primary.lifetimeMs)
            throw BundleDecodeStatus::EXPIRED;
        result.status = BundleDecodeStatus::ACCEPTED;
        return result;
    }
};

} // namespace

bool BundleEncoding::isSupportedSource(const std::string& eid)
{
    return validEid(eid, true);
}

bool BundleEncoding::isSupportedDestination(const std::string& eid)
{
    return validEid(eid, false);
}

size_t BundleEncoding::getEncodedSize(const BundlePrimaryBlock& primary, size_t payloadLength)
{
    if (!validEid(primary.destination, false) || !validEid(primary.source, true) ||
        !validExpiry(primary.creationMs, primary.lifetimeMs))
        throw std::invalid_argument("Invalid DTN primary block");
    if (payloadLength > MAX_BUNDLE_BYTES)
        throw std::length_error("DTN payload exceeds UDP envelope");
    const auto eidSize = [](std::string_view eid) {
        const auto length = eid.size() - 4;
        return 3 + argumentBytes(length) + length;
    };
    // Outer array marker and break, primary fixed fields, 2 EIDs, timestamp, lifetime, two CRCs and payload header.
    const auto size = 29 + eidSize(primary.destination) + eidSize(primary.source) +
                      argumentBytes(primary.creationMs) + argumentBytes(primary.sequence) +
                      argumentBytes(primary.lifetimeMs) + argumentBytes(payloadLength) + payloadLength;
    if (size > MAX_BUNDLE_BYTES)
        throw std::length_error("DTN bundle exceeds UDP envelope");
    return size;
}

std::vector<uint8_t> BundleEncoding::encode(const BundlePrimaryBlock& primary, const std::vector<uint8_t>& payload)
{
    std::vector<uint8_t> wire;
    wire.reserve(getEncodedSize(primary, payload.size()));
    wire.insert(wire.end(), {INDEFINITE_ARRAY, 0x89, 7, MUST_NOT_FRAGMENT, 2});
    appendEid(wire, primary.destination);
    appendEid(wire, primary.source);
    wire.insert(wire.end(), {0x82, 1, 0, 0x82});
    appendHead(wire, 0, primary.creationMs);
    appendHead(wire, 0, primary.sequence);
    appendHead(wire, 0, primary.lifetimeMs);
    appendCrc(wire, 1);
    const auto blockStart = wire.size();
    wire.insert(wire.end(), {0x86, 1, 1, 0, 2});
    appendHead(wire, BYTES, payload.size());
    wire.insert(wire.end(), payload.begin(), payload.end());
    appendCrc(wire, blockStart);
    wire.push_back(BREAK);
    return wire;
}

BundleDecodeResult BundleEncoding::decode(const std::vector<uint8_t>& wire, uint64_t nowMs, size_t maxBytes)
{
    BundleDecodeResult result;
    if (wire.size() > std::min(maxBytes, MAX_BUNDLE_BYTES))
        result.status = BundleDecodeStatus::OVERSIZE;
    else {
        try {
            return BundleReader(wire).decode(nowMs);
        }
        catch (BundleDecodeStatus error) {
            result.status = error;
        }
    }
    return result;
}

} // namespace inet::dtn
