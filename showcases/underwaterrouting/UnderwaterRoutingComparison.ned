// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwaterrouting;

import inet.applications.underwaterrouting.UnderwaterForwarder;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.networklayer.ipv4.RoutingTableRecorder;
import inet.node.contract.INetworkNode;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

simple MeasuredUnderwaterForwarder extends UnderwaterForwarder
{
    parameters:
        @statistic[submission](source=count(packetSent); record=vector; interpolationmode=none);
        @statistic[delivery](source=count(packetReceived); record=vector; interpolationmode=none);
}

network UnderwaterRoutingComparison
{
    parameters:
        bool recordRoutes = default(false);
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        recorder: RoutingTableRecorder if recordRoutes;
        source: <default("StandardHost")> like INetworkNode;
        relayA: <default("StandardHost")> like INetworkNode;
        relayB: <default("StandardHost")> like INetworkNode;
        sink: <default("StandardHost")> like INetworkNode;
}
