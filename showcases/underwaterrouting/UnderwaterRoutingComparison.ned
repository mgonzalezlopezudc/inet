// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwaterrouting;

import inet.applications.underwaterrouting.UnderwaterForwarder;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.networklayer.ipv4.RoutingTableRecorder;
import inet.node.contract.INetworkNode;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Records cumulative application submissions and deliveries for the underwater routing
// comparison.
//
simple MeasuredUnderwaterForwarder extends UnderwaterForwarder
{
    parameters:
        @statistic[submission](source=count(packetSent); record=vector; interpolationmode=none); // Cumulative packets sent by the forwarding application.
        @statistic[delivery](source=count(packetReceived); record=vector; interpolationmode=none); // Cumulative packets delivered to the receiving application.
}

// Places two potential relays between a source and sink on a common acoustic medium to
// compare relay selection and duplicate suppression.
//
network UnderwaterRoutingComparison
{
    parameters:
        bool recordRoutes = default(false); // Enable recording of routing table changes.
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        recorder: RoutingTableRecorder if recordRoutes;
        source: <default("StandardHost")> like INetworkNode {
            @display("i=maritime/sensor");
        }
        relayA: <default("StandardHost")> like INetworkNode {
            @display("i=maritime/relay");
        }
        relayB: <default("StandardHost")> like INetworkNode {
            @display("i=maritime/relay");
        }
        sink: <default("StandardHost")> like INetworkNode {
            @display("i=maritime/buoy");
        }
}
