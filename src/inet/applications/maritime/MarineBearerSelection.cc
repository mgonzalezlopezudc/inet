// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineBearerSelection.h"

#include <algorithm>
#include <cmath>

#include "inet/applications/maritime/MarineObservationTiming.h"

namespace inet::marineobservation {

std::optional<BearerId> selectBearer(const std::vector<BearerEstimate>& candidates,
        simtime_t now, std::optional<simtime_t> deadline, UtilityMetric metric,
        double energyFloor, double margin, std::optional<BearerId> previous)
{
    if (!std::isfinite(energyFloor) || energyFloor <= 0 || !std::isfinite(margin) || margin < 0 || margin > 1)
        throw cRuntimeError("Invalid bearer selection utility configuration");
    struct Scored { BearerId id; simtime_t arrival; double utility; double energy; };
    std::optional<Scored> best, prior;
    for (const auto& candidate : candidates) {
        if (!std::isfinite(candidate.probability) || candidate.probability < 0 || candidate.probability > 1 ||
            !std::isfinite(candidate.energy) || candidate.energy < 0 || candidate.delay < SIMTIME_ZERO)
            throw cRuntimeError("Invalid bearer estimate");
        if (!candidate.ready || candidate.probability == 0 || candidate.delay > SimTime::getMaxTime() - now)
            continue;
        auto arrival = now + candidate.delay;
        if (deadline && arrival >= *deadline)
            continue;
        auto divisor = metric == UtilityMetric::DELAY ?
            std::max(candidate.delay.dbl(), SimTime::fromRaw(1).dbl()) : std::max(candidate.energy, energyFloor);
        auto utility = candidate.probability / divisor;
        if (!std::isfinite(utility))
            throw cRuntimeError("Nonfinite bearer utility");
        Scored current{candidate.id, arrival, utility, candidate.energy};
        if (previous == current.id)
            prior = current;
        if (!best || current.utility > best->utility ||
            (current.utility == best->utility && (current.arrival < best->arrival ||
             (current.arrival == best->arrival && (current.energy < best->energy ||
              (current.energy == best->energy && current.id < best->id))))))
            best = current;
    }
    if (best && prior && best->utility / (1 + margin) <= prior->utility)
        return prior->id;
    return best ? std::optional(best->id) : std::nullopt;
}

} // namespace inet::marineobservation
