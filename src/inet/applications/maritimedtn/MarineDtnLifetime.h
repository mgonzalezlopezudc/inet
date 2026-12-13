// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEDTNLIFETIME_H
#define __INET_MARINEDTNLIFETIME_H

#include <optional>

#include "inet/common/INETDefs.h"

namespace inet::marineobservation {

/**
 * @ingroup maritime_observations
 *
 * Return the largest lifetime in milliseconds whose last valid bucket ends by the exclusive
 * deadline. Zero is valid for one bucket. No value means that even this lifetime cannot be used.
 */
inline std::optional<uint64_t> computeDtnLifetimeMillis(simtime_t now, simtime_t deadline)
{
    if (now < SIMTIME_ZERO || deadline <= now || SimTime::getScaleExp() > -3)
        return std::nullopt;
    const auto ticksPerMillisecond = SimTime(1, SIMTIME_MS).raw();
    const auto creationMs = now.raw() / ticksPerMillisecond;
    const auto firstExpiredMs = deadline.raw() / ticksPerMillisecond;
    if (firstExpiredMs <= creationMs)
        return std::nullopt;
    return firstExpiredMs - creationMs - 1;
}

} // namespace inet::marineobservation

#endif
