// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICSLOTTIMING_H
#define __INET_ACOUSTICSLOTTIMING_H

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include "inet/common/INETDefs.h"

namespace inet {

/**
 * @ingroup maritime_acoustic
 *
 * Computes shared slot boundaries in integer simulation ticks. The same calculation supports
 * unrestricted slotted access and a periodic TDMA assignment.
 */
class INET_API AcousticSlotTiming
{
  public:
    /**
     * Read a duration in seconds and reject conversion loss beyond one floating-point rounding
     * step.
     */
    static simtime_t readTime(const cPar& parameter)
    {
        auto value = parameter.doubleValue();
        if (!std::isfinite(value))
            throw cRuntimeError("Nonfinite %s", parameter.getName());
        auto time = SimTime(value);
        auto seconds = static_cast<double>(time.raw()) / SimTime::getScale();
        if (value != seconds && std::nextafter(value, seconds) != seconds)
            throw cRuntimeError("%s is not representable at the simulation time resolution", parameter.getName());
        return time;
    }

    /**
     * Find the first assigned boundary at or after now and strictly after lastIndex. Times are raw
     * ticks. Use -1 before the first slot. Overflow yields no index.
     */
    static std::optional<int64_t> nextIndex(int64_t now, int64_t epoch, int64_t duration,
                                             int64_t lastIndex, int64_t count = 1, int64_t assigned = 0)
    {
        if (now < 0 || epoch < 0 || duration <= 0 || lastIndex < -1 ||
            count <= 0 || assigned < 0 || assigned >= count)
            throw cRuntimeError("Invalid acoustic slot timing parameters");
        auto delta = std::max(now, epoch) - epoch;
        auto index = delta / duration;
        if (delta % duration != 0) {
            if (index == INT64_MAX)
                return std::nullopt;
            index++;
        }
        if (index <= lastIndex) {
            if (lastIndex == INT64_MAX)
                return std::nullopt;
            index = lastIndex + 1;
        }
        auto remainder = index % count;
        auto adjustment = assigned >= remainder ? assigned - remainder : count - (remainder - assigned);
        if (index > INT64_MAX - adjustment)
            return std::nullopt;
        index += adjustment;
        if (index > (INT64_MAX - epoch) / duration)
            return std::nullopt;
        return index;
    }

    /**
     * Convert an index to a boundary using an epoch and duration in ticks. Invalid or
     * unrepresentable boundaries raise an error.
     */
    static simtime_t timeOf(int64_t epoch, int64_t duration, int64_t index)
    {
        if (epoch < 0 || duration <= 0 || index < 0 || index > (INT64_MAX - epoch) / duration)
            throw cRuntimeError("Acoustic slot boundary is unrepresentable");
        return SimTime::fromRaw(epoch + index * duration);
    }
};

} // namespace inet

#endif
