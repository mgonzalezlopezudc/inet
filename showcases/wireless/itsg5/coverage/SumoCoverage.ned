//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5.coverage;

import inet.environment.sumo.SumoCoverageProbe;
import inet.environment.sumo.SumoPhysicalEnvironment;
import inet.mobility.sumo.SumoScenarioManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;

// Probe the loss models directly, without generating interfering radio traffic.
network SumoCoverage
{
    submodules:
        sumoManager: SumoScenarioManager;
        physicalEnvironment: SumoPhysicalEnvironment;
        radioMedium: Ieee80211ScalarRadioMedium;
        probe: SumoCoverageProbe;
}
