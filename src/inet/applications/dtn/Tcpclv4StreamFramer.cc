// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/dtn/Tcpclv4StreamFramer.h"

#include <algorithm>
#include <array>
#include <stdexcept>

namespace inet::dtn {

namespace {

uint64_t readUnsigned(const std::vector<uint8_t>& bytes, size_t offset, size_t length)
{
    uint64_t value = 0;
    for (size_t i = 0; i < length; ++i)
        value = (value << 8) | bytes[offset + i];
    return value;
}

std::optional<size_t> complete(size_t available, size_t length)
{
    return available >= length ? std::optional(length) : std::nullopt;
}

} // namespace

Tcpclv4StreamFramer::Tcpclv4StreamFramer(size_t maxSegmentBytes, size_t maxExtensionBytes) :
    maxSegmentBytes(maxSegmentBytes),
    maxExtensionBytes(maxExtensionBytes)
{
    if (!maxSegmentBytes || maxSegmentBytes > SIZE_MAX - 25 - UINT16_MAX ||
        maxExtensionBytes > SIZE_MAX - 25 - UINT16_MAX - maxSegmentBytes)
        throw std::invalid_argument("Invalid TCPCL frame limits");
}

std::optional<size_t> Tcpclv4StreamFramer::contactLength(const std::vector<uint8_t>& bytes)
{
    constexpr std::array<uint8_t, 4> magic{0x64, 0x74, 0x6e, 0x21};
    if (!std::equal(magic.begin(), magic.begin() + std::min(bytes.size(), magic.size()), bytes.begin()))
        throw std::invalid_argument("Invalid TCPCL contact magic");
    // The session owner negotiates the version and flags.
    return complete(bytes.size(), 6);
}

std::optional<size_t> Tcpclv4StreamFramer::messageLength(const std::vector<uint8_t>& bytes) const
{
    const auto available = bytes.size();
    if (!available)
        return std::nullopt;
    switch (bytes[0]) {
        case 0x01: { // XFER_SEGMENT
            if (available < 10)
                return std::nullopt;
            size_t lengthOffset = 10;
            if (bytes[1] & 0x02) {
                if (available < 14)
                    return std::nullopt;
                const auto extensions = readUnsigned(bytes, 10, 4);
                if (extensions > maxExtensionBytes)
                    throw std::length_error("TCPCL transfer extension block exceeds configured limit");
                lengthOffset = 14 + extensions;
            }
            if (available < lengthOffset + 8)
                return std::nullopt;
            const auto payload = readUnsigned(bytes, lengthOffset, 8);
            if (payload > maxSegmentBytes)
                throw std::length_error("TCPCL segment exceeds configured limit");
            return complete(available, lengthOffset + 8 + payload);
        }
        case 0x02: // XFER_ACK
            return complete(available, 18);
        case 0x03: // XFER_REFUSE
            return complete(available, 10);
        case 0x04: // KEEPALIVE
            return 1;
        case 0x05: // SESS_TERM
        case 0x06: // MSG_REJECT
            return complete(available, 3);
        case 0x07: { // SESS_INIT
            if (available < 21)
                return std::nullopt;
            const size_t extensionOffset = 21 + readUnsigned(bytes, 19, 2);
            if (available < extensionOffset + 4)
                return std::nullopt;
            const auto extensions = readUnsigned(bytes, extensionOffset, 4);
            if (extensions > maxExtensionBytes)
                throw std::length_error("TCPCL session extension block exceeds configured limit");
            return complete(available, extensionOffset + 4 + extensions);
        }
        default:
            throw std::invalid_argument("Unknown TCPCL message type");
    }
}

} // namespace inet::dtn
