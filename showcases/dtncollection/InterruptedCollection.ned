// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.showcases.dtncollection;

import inet.common.scenario.ScenarioManager;

// Interrupt just the relay's bundle agent after the collection contact.
network InterruptedCollection extends DtnCollection
{
    submodules:
        scenarioManager: ScenarioManager;
}
