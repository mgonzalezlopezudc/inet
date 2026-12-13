// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.ais.vesseltracking;

import inet.common.scenario.ScenarioManager;
import inet.showcases.ais.trafficdensity.AisTrafficDensity;

// Uses scheduled scenario events to exercise tracking as the receiver's observations of
// the fleet change over time.
//
network AisVesselTrackingShowcase extends AisTrafficDensity
{
    submodules:
        scenarioManager: ScenarioManager;
}
