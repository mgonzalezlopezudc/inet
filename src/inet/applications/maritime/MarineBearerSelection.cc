// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineBearerSelection.h"

#include <algorithm>
#include <cmath>

#include "inet/applications/maritime/MarineObservationTiming.h"

namespace inet::marineobservation {

BearerSelectionConfig readBearerSelectionConfig(cComponent *component)
{
    BearerSelectionConfig result;
    std::string mode = component->par("bearerSelectionMode").stringValue();
    std::string metric = component->par("bearerUtilityMetric").stringValue();
    if (mode != "legacy" && mode != "adaptive")
        throw cRuntimeError("Invalid bearer selection mode");
    if (metric != "delay" && metric != "energy")
        throw cRuntimeError("Invalid bearer utility metric");
    result.adaptive = mode == "adaptive";
    result.metric = metric == "delay" ? UtilityMetric::DELAY : UtilityMetric::ENERGY;
    result.margin = component->par("bearerSwitchMargin").doubleValue();
    result.energyFloor = component->par("bearerEnergyFloor").doubleValueInUnit("J");
    if (!std::isfinite(result.margin) || result.margin < 0 || result.margin > 1 ||
        !std::isfinite(result.energyFloor) || result.energyFloor <= 0 ||
        (!result.adaptive && (result.metric != UtilityMetric::DELAY || result.margin != 0 || result.energyFloor != 1e-9)))
        throw cRuntimeError("Invalid bearer selection utility configuration");
    return result;
}

BearerEstimate readBearerEstimate(cComponent *component, const char *prefix, BearerId id, bool adaptive)
{
    std::string base(prefix);
    auto probability = component->par((base + "DeliveryProbability").c_str()).doubleValue();
    auto delay = component->par((base + "EstimatedDelay").c_str()).doubleValueInUnit("s");
    auto energy = component->par((base + "AttemptEnergy").c_str()).doubleValueInUnit("J");
    if (!adaptive) {
        if (probability != -1 || delay != -1 || energy != -1)
            throw cRuntimeError("Bearer estimates require adaptive mode");
        return {id, 0, SIMTIME_ZERO, 0, false};
    }
    if (!std::isfinite(probability) || probability < 0 || probability > 1 ||
        !std::isfinite(delay) || delay < 0 || !std::isfinite(energy) || energy < 0 ||
        delay > SimTime::getMaxTime().dbl())
        throw cRuntimeError("Invalid bearer estimate");
    return {id, probability, readDuration(component->par((base + "EstimatedDelay").c_str())), energy, false};
}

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
