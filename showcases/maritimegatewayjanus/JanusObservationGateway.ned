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
    submodules:
        radioMedium: AcousticRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        sensor: JanusNode {
            @display("p=100,230;i=maritime/sensor");
        }
        receiver: MarineJanusReceiver {
            @display("p=100,110;i=maritime/sensor");
        }
        buoy: StandardHost {
            @display("p=150,110;i=maritime/buoy");
        }
        shore: StandardHost {
            @display("p=310,110;i=maritime/shore");
        }
    connections allowunconnected:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
