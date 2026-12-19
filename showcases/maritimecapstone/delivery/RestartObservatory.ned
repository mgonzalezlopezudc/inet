// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.showcases.maritimecapstone.delivery;

import inet.common.scenario.ScenarioManager;
import inet.showcases.maritimecapstone.SmartOceanObservatory;

// Interrupt the bundle agent independently of the UDP convergence layer.
network RestartObservatory extends SmartOceanObservatory
{
    submodules:
        scenarioManager: ScenarioManager;
}
