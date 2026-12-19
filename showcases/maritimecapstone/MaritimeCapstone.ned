// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimecapstone;

import inet.applications.dtn.BundleProtocolAgent;
import inet.linklayer.vdes.ter.VdeTerMac;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import inet.visualizer.osg.scene.MaritimeOsgVisualizer;

module CapstoneDtnBuoy extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=480,120");
        }
        terMac: VdeTerMac {
            @display("p=480,220");
        }
    connections allowunconnected:
        app[0].dtnRequestOut --> agent.producerIn++;
        agent.producerOut++ --> app[0].dtnResultIn;
        app[1].bundleOut --> agent.bundleIn;
        app[0].vdeSocketOut --> terMac.appIn;
        terMac.appOut --> app[0].vdeSocketIn;
}

module CapstoneDtnShore extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=480,120");
        }
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
        app[1].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[1].bundleIn;
}

network MaritimeCapstoneNetwork
{
    parameters:
        bool enable3d = default(false);
        @display("bgb=700,400");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=220,50");
        }
        opticalMedium: OpticalRadioMedium {
            @display("p=360,50");
        }
        visualizer: MaritimeOsgVisualizer if enable3d {
            @display("p=520,50");
        }
        sensor: StandardHost {
            @display("p=120,300");
        }
        auv: StandardHost {
            @display("p=120,180");
        }
        buoy: CapstoneDtnBuoy {
            @display("p=340,220");
        }
        shore: CapstoneDtnShore {
            @display("p=580,220");
        }
    connections allowunconnected:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}

network MaritimeCapstoneMultiHop
{
    parameters:
        bool enable3d = default(false);
        @display("bgb=700,400");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=240,50");
        }
        visualizer: MaritimeOsgVisualizer if enable3d {
            @display("p=440,50");
        }
        deepAuv: StandardHost {
            @display("p=120,320");
        }
        relay: StandardHost {
            @display("p=340,210");
        }
        buoy: StandardHost {
            @display("p=560,110");
        }
}
