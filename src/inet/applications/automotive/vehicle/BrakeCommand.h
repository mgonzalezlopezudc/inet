//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BRAKECOMMAND_H
#define __INET_BRAKECOMMAND_H

#include <cstdint>
#include <optional>
#include <vector>

namespace inet::automotive {

/**
 * Experiment-specific eight-byte snapshot. All fields are big-endian.
 * The cancellation flag marks a withdrawn brake request, including an
 * update to a different cause. Another action may still require braking.
 */
struct BrakeCommand
{
    uint8_t serial;
    uint32_t generationMs;
    uint16_t validityMs;
    uint8_t decelerationTenths; // 0 for release, otherwise 0.1 m/s² per unit.
    bool cancellation;

    int64_t expirationMs() const { return static_cast<int64_t>(generationMs) + validityMs; }

    bool isNewerThan(const BrakeCommand& previous) const
    {
        if (generationMs != previous.generationMs)
            return generationMs > previous.generationMs;
        // The sequence wraps. Only commands generated within one millisecond
        // need serial ordering, with fewer than 128 intervening commands.
        auto distance = static_cast<uint8_t>(serial - previous.serial);
        return distance != 0 && distance < 128;
    }

    std::vector<uint8_t> encode() const
    {
        return {serial, static_cast<uint8_t>(generationMs >> 24), static_cast<uint8_t>(generationMs >> 16),
                static_cast<uint8_t>(generationMs >> 8), static_cast<uint8_t>(generationMs),
                static_cast<uint8_t>(validityMs >> 8), static_cast<uint8_t>(validityMs),
                static_cast<uint8_t>(decelerationTenths | (cancellation ? 0x80 : 0))};
    }

    static std::optional<BrakeCommand> decode(const std::vector<uint8_t>& bytes)
    {
        // FlexRay and Ethernet may pad the eight-byte application payload.
        if (bytes.size() < 8)
            return std::nullopt;
        uint32_t generation = (uint32_t(bytes[1]) << 24) | (uint32_t(bytes[2]) << 16) |
                (uint32_t(bytes[3]) << 8) | bytes[4];
        uint16_t validity = (bytes[5] << 8) | bytes[6];
        uint8_t deceleration = bytes[7] & 0x7f;
        bool cancellation = bytes[7] & 0x80;
        if (deceleration == 0 ? !cancellation || validity != 0 : validity == 0)
            return std::nullopt;
        return BrakeCommand{bytes[0], generation, validity, deceleration, cancellation};
    }
};

} // namespace inet::automotive

#endif
