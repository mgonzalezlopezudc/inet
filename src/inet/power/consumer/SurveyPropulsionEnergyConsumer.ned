// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.power.consumer;

import inet.power.base.EpEnergyConsumerBase;

// Uses a prescribed survey power timeline or live underwater mission phases.
simple SurveyPropulsionEnergyConsumer extends EpEnergyConsumerBase
{
    parameters:
        string energySourceModule = default("^.energyStorage"); // Path to the node's energy source for power accounting.
        object phases = default([]); // Array of maps with a start time and a power. End with a zero-power phase.
        string missionModule = default(""); // Live phase signal source. Set phases only in timeline mode.
        double movingPower @unit(W) = default(0W); // Live approach and departure power.
        double dwellPower @unit(W) = default(0W); // Live sampling dwell power.
        @class(SurveyPropulsionEnergyConsumer);
        @display("i=maritime/auv_propulsion");
}
