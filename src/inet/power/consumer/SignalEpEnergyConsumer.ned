// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.power.consumer;

import inet.power.base.EpEnergyConsumerBase;

// Integrates piecewise constant device loads with an EP energy source. Signal
// samples are absolute power in watts, held until the next sample.
simple SignalEpEnergyConsumer extends EpEnergyConsumerBase
{
    parameters:
        string energySourceModule = default("^.energyStorage");
        string deviceModule;
        string powerSignal;
        double initialPower @unit(W);
        @class(SignalEpEnergyConsumer);
}
