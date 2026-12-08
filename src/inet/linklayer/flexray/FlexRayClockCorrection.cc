//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayClockCorrection.h"

#include <algorithm>

namespace inet::flexray {

void FlexRayClockCorrection::beginCycle(int capacity, int configuredLocalId, int cycleCount, bool includeLocal, std::array<bool, 2> channels)
{
    this->capacity = capacity;
    if (cycleCount % 2 == 0) {
        measurements.clear();
        localId = includeLocal && configuredLocalId != 0 ? configuredLocalId : 0;
    }
    localIncluded = includeLocal && configuredLocalId != 0 && localId == configuredLocalId;
    if (localIncluded) {
        int parity = cycleCount % 2;
        for (int channel = 0; channel < 2; channel++) {
            if (channels[channel])
                measurements[localId][parity][channel] = 0;
        }
    }
}

bool FlexRayClockCorrection::measure(int id, int channel, int cycle, int deviation)
{
    auto it = measurements.find(id);
    if (it == measurements.end()) {
        if (static_cast<int>(measurements.size()) >= capacity)
            return false;
        it = measurements.try_emplace(id).first;
    }
    if (localId != 0 && id == localId)
        return true;
    auto& sample = it->second[cycle % 2][channel];
    if (!sample)
        sample = deviation;
    return true;
}

int FlexRayClockCorrection::midpoint(std::vector<int> values)
{
    // PS10 §8.6.1 and Figure 8-16.
    if (values.empty())
        return 0;
    std::sort(values.begin(), values.end());
    int discarded = values.size() > 7 ? 2 : values.size() >= 3 ? 1 : 0;
    return (static_cast<int64_t>(values[discarded]) + values[values.size() - 1 - discarded]) / 2;
}

FlexRayClockCorrection::Term FlexRayClockCorrection::bounded(int value, int limit)
{
    int clipped = std::clamp(value, -limit, limit);
    return {clipped, clipped == value ? VALID : EXCEEDS_BOUNDS};
}

FlexRayClockCorrection::Term FlexRayClockCorrection::getOffset(int cycle, int limit) const
{
    std::vector<int> offsets;
    for (const auto& [id, samples] : measurements) {
        const auto& [a, b] = samples[cycle % 2];
        if (a && b)
            offsets.push_back(std::min(*a, *b));
        else if (a || b)
            offsets.push_back(a ? *a : *b);
    }
    if (offsets.size() <= static_cast<size_t>(localIncluded))
        return {0, MISSING_TERM};
    return bounded(midpoint(std::move(offsets)), limit);
}

FlexRayClockCorrection::Term FlexRayClockCorrection::getRate(int previousRate, int damping, int limit) const
{
    std::vector<int> rates;
    for (const auto& [id, samples] : measurements) {
        int total = 0;
        int pairs = 0;
        for (int channel = 0; channel < 2; channel++) {
            if (samples[0][channel] && samples[1][channel]) {
                total += *samples[1][channel] - *samples[0][channel];
                pairs++;
            }
        }
        if (pairs != 0)
            rates.push_back(total / pairs);
    }
    if (rates.size() <= static_cast<size_t>(localIncluded))
        return {previousRate, MISSING_TERM};
    int rate = previousRate + midpoint(std::move(rates));
    rate -= std::clamp(rate, -damping, damping);
    return bounded(rate, limit);
}

int FlexRayClockCorrection::elapsedMicroticks(int macroticks, int macroPerPeriod, int microPerPeriod)
{
    // PS10 Figure 8-25: add microPerPeriod at each macrotick and subtract
    // macroPerPeriod at each microtick until the accumulator reaches zero.
    ASSERT(macroticks >= 0 && macroPerPeriod > 0 && microPerPeriod >= macroPerPeriod);
    return (static_cast<int64_t>(macroticks) * microPerPeriod + macroPerPeriod - 1) / macroPerPeriod;
}

} // namespace inet::flexray
