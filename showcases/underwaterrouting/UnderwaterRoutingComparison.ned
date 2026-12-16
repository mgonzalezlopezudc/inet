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
        @display("bgb=620,400");
        @figure[sky](type=rectangle; pos=0,0; size=620,76; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterShallow](type=rectangle; pos=0,76; size=620,104; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterMid](type=rectangle; pos=0,180; size=620,112; fillColor=#8ac5e6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,292; size=620,108; fillColor=#5799c4; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,76,620,76; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[surfaceLabel](type=text; pos=14,82; text="Surface (Z = 0 m)"; color=#103550; zIndex=-1);
        @figure[midLabel](type=text; pos=14,186; text="Relay layer"; color=#103550; zIndex=-1);
        @figure[deepLabel](type=text; pos=14,372; text="Seabed sensor layer"; color=#ffffff; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,38;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=545,38;is=s");
        }
        recorder: RoutingTableRecorder if recordRoutes {
            @display("p=460,38;is=s");
        }
        source: <default("StandardHost")> like INetworkNode {
            @display("p=310,338;i=maritime/sensor");
        }
        relayA: <default("StandardHost")> like INetworkNode {
            @display("p=195,195;i=maritime/relay");
        }
        relayB: <default("StandardHost")> like INetworkNode {
            @display("p=425,235;i=maritime/relay");
        }
        sink: <default("StandardHost")> like INetworkNode {
            @display("p=310,76;i=maritime/buoy");
        }
}
