// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEBEARERSELECTION_H
#define __INET_MARINEBEARERSELECTION_H

#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::marineobservation {

/**
 * @ingroup maritime_observations
 *
 * Identifies an observation transport and provides the final tie break between equally ranked
 * candidates.
 */
enum class BearerId { ACOUSTIC = 0, OPTICAL = 1, UDP = 2, TER = 3, SAT = 4, DTN = 5 };
/**
 * @ingroup maritime_observations
 *
 * Selects the cost used to normalize estimated delivery probability when ranking ready bearers.
 */
enum class UtilityMetric { DELAY = 0, ENERGY = 1 };

/**
 * @ingroup maritime_observations
 *
 * Describes one bearer at the decision instant. Readiness is evaluated separately from the
 * configured probability, delay and energy estimates.
 */
struct BearerEstimate {
    BearerId id;
    double probability;
    simtime_t delay;
    double energy;
    bool ready;
};

/**
 * @ingroup maritime_observations
 *
 * Controls adaptive ranking and the margin for switching away from the previous bearer.
 */
struct BearerSelectionConfig {
    bool adaptive = false;
    UtilityMetric metric = UtilityMetric::DELAY;
    double margin = 0;
    double energyFloor = 1e-9;
};

/**
 * @ingroup maritime_observations
 *
 * Validate the component's utility metric and switching parameters.
 */
INET_API BearerSelectionConfig readBearerSelectionConfig(cComponent *component);
/**
 * @ingroup maritime_observations
 *
 * Read the estimates for one parameter prefix. The caller must set readiness for the current
 * decision.
 */
INET_API BearerEstimate readBearerEstimate(cComponent *component, const char *prefix, BearerId id, bool adaptive);

/**
 * @ingroup maritime_observations
 *
 * Rank ready candidates by delivery probability per unit delay or energy. Arrival must precede the
 * deadline. Keep the previous eligible bearer unless the best utility exceeds its utility times (1
 * + margin). Return no value if none qualifies. Commit history only after handoff.
 */
INET_API std::optional<BearerId> selectBearer(const std::vector<BearerEstimate>& candidates,
        simtime_t now, std::optional<simtime_t> deadline, UtilityMetric metric,
        double energyFloor, double margin, std::optional<BearerId> previous);

} // namespace inet::marineobservation

#endif
