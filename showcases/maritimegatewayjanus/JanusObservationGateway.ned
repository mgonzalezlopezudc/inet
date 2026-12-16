// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegatewayjanus;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.node.janus.JanusNode;
import inet.node.maritimejanus.MarineJanusReceiver;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Converts a received JANUS event into an observation for forwarding through the buoy to
// the shore sink.
//
network JanusObservationGateway
{
    parameters:
        @display("bgb=540,300");
        @figure[sky](type=rectangle; pos=0,0; size=540,76; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,76; size=355,114; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,190; size=355,110; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[shoreLand](type=rectangle; pos=355,76; size=185,224; fillColor=#e2e6ea; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,76,355,76; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[coastLine](type=line; points=355,76,355,300; lineColor=#7f98ab; lineWidth=2; zIndex=-2);
        @figure[seaLabel](type=text; pos=14,82; text="JANUS Acoustic Link"; color=#103550; zIndex=-1);
        @figure[shoreLabel](type=text; pos=370,82; text="Shore"; color=#103550; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        radioMedium: AcousticRadioMedium {
            @display("p=465,38;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,38;is=s");
        }
        sensor: JanusNode {
            @display("p=115,245;i=maritime/sensor");
        }
        receiver: MarineJanusReceiver {
            @display("p=175,145;i=maritime/relay");
        }
        buoy: StandardHost {
            @display("p=270,115;i=maritime/buoy");
        }
        shore: StandardHost {
            @display("p=450,150;i=maritime/shore");
        }
    connections allowunconnected:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
