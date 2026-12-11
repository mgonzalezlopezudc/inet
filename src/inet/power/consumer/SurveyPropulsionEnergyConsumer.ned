// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.power.consumer;

import inet.power.base.EpEnergyConsumerBase;

// Reads a finite electrical power timeline matching a prescribed survey.
simple SurveyPropulsionEnergyConsumer extends EpEnergyConsumerBase
{
    parameters:
        string energySourceModule = default("^.energyStorage");
        object phases; // Array of maps with a start time and a power. End with a zero-power phase.
        @class(SurveyPropulsionEnergyConsumer);
}
