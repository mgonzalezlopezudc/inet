// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwaterrouting;

import inet.applications.underwaterrouting.UnderwaterForwarder;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

simple MeasuredUnderwaterForwarder extends UnderwaterForwarder
{
    parameters:
        @statistic[submission](source=count(packetSent); record=vector; interpolationmode=none);
        @statistic[delivery](source=count(packetReceived); record=vector; interpolationmode=none);
}

network UnderwaterRoutingComparison
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        source: StandardHost;
        relayA: StandardHost;
        relayB: StandardHost;
        sink: StandardHost;
}
