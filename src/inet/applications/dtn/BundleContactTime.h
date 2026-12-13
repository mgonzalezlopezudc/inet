//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_BUNDLECONTACTTIME_H
#define __INET_BUNDLECONTACTTIME_H

#include <charconv>
#include <string_view>

#include "inet/common/INETDefs.h"

namespace inet::dtn::bundlecontact {

/**
 * @ingroup maritime_dtn
 *
 * Parse the entire unsigned decimal token or throw a configuration error.
 */
inline uint64_t parseUnsigned(std::string_view text, const char *description)
{
    uint64_t value;
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size())
        throw cRuntimeError("Invalid %s: %.*s", description, static_cast<int>(text.size()), text.data());
    return value;
}

/**
 * @ingroup maritime_dtn
 *
 * Convert decimal seconds to ticks and reject fractions that would require rounding.
 */
inline simtime_t parseSeconds(std::string_view text)
{
    const auto dot = text.find('.');
    const auto whole = parseUnsigned(text.substr(0, dot), "contact time");
    const auto ticksPerSecond = SimTime(1).raw();
    const auto maxTicks = SimTime::getMaxTime().raw();
    if (whole > static_cast<uint64_t>(maxTicks / ticksPerSecond))
        throw cRuntimeError("Contact time exceeds simulation range");
    auto ticks = static_cast<int64_t>(whole) * ticksPerSecond;
    if (dot != std::string_view::npos) {
        auto fraction = text.substr(dot + 1);
        if (fraction.empty())
            throw cRuntimeError("Missing fractional part in contact time");
        while (!fraction.empty() && fraction.back() == '0')
            fraction.remove_suffix(1);
        if (fraction.size() > static_cast<size_t>(-SimTime::getScaleExp()))
            throw cRuntimeError("Contact time is not exactly representable");
        int64_t scale = ticksPerSecond;
        for (size_t i = 0; i < fraction.size(); ++i)
            scale /= 10;
        if (!fraction.empty()) {
            const auto part = static_cast<int64_t>(parseUnsigned(fraction, "contact time fraction")) * scale;
            if (part > maxTicks - ticks)
                throw cRuntimeError("Contact time exceeds simulation range");
            ticks += part;
        }
    }
    return SimTime::fromRaw(ticks);
}

} // namespace inet::dtn::bundlecontact

#endif
