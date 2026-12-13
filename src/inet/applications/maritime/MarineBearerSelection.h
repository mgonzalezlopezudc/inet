// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEBEARERSELECTION_H
#define __INET_MARINEBEARERSELECTION_H

#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::marineobservation {

enum class BearerId { ACOUSTIC = 0, OPTICAL = 1, UDP = 2, TER = 3, SAT = 4 };
enum class UtilityMetric { DELAY = 0, ENERGY = 1 };

struct BearerEstimate {
    BearerId id;
    double probability;
    simtime_t delay;
    double energy;
    bool ready;
};

struct BearerSelectionConfig {
    bool adaptive = false;
    UtilityMetric metric = UtilityMetric::DELAY;
    double margin = 0;
    double energyFloor = 1e-9;
};

INET_API BearerSelectionConfig readBearerSelectionConfig(cComponent *component);
INET_API BearerEstimate readBearerEstimate(cComponent *component, const char *prefix, BearerId id, bool adaptive);

// Selects from a snapshot. The caller commits history only after handoff.
INET_API std::optional<BearerId> selectBearer(const std::vector<BearerEstimate>& candidates,
        simtime_t now, std::optional<simtime_t> deadline, UtilityMetric metric,
        double energyFloor, double margin, std::optional<BearerId> previous);

} // namespace inet::marineobservation

#endif
