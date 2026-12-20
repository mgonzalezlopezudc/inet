// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegateway;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.common.contract.packetlevel.IRadioMedium;

// Displays an acoustic collection scene with a buoy forwarding observations to shore over
// Ethernet.
//
network ChartedGateway
{
    parameters:
        @display("bgb=435,300");
        @figure[chart](type=image; image="maps/underwatersynthetic"; pos=0,0; size=300,300; anchor=nw; zIndex=-2);
        @figure[path](type=polyline; points=50,50,150,100,250,150; lineColor=orange; lineWidth=2; zIndex=-1);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=365,35");
        }
        acousticMedium: <default("AcousticRadioMedium")> like IRadioMedium {
            @display("p=365,110");
        }
        survey: StandardHost {
            @display("p=50,50;i=maritime/auv;t=Survey start,n");
        }
        sensor: StandardHost {
            @display("p=250,250;i=maritime/sensor");
        }
        buoy: StandardHost {
            @display("p=150,150;i=maritime/buoy");
        }
        vessel: StandardHost {
            @display("p=100,200;i=maritime/research_vessel");
        }
        shore: StandardHost {
            @display("p=290,100;i=maritime/shore");
        }
    connections:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
