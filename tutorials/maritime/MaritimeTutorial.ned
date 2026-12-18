//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.tutorials.maritime;

import inet.applications.dtn.BundleProtocolAgent;
import inet.linklayer.vdes.ter.VdeTerMac;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import inet.visualizer.osg.scene.MaritimeOsgVisualizer;

// Step 1: A single seabed sensor transmitting UDP datagrams over an
// analytical underwater acoustic channel to a surface buoy.
network Step1AcousticLink
{
    parameters:
        @display("bgb=520,300");
        @figure[airBand](type=rectangle; pos=0,0; size=520,96; fillColor=#eef6fc; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,96; size=520,204; fillColor=#9fd1ec; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,96,520,96; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=70,44;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=200,44;is=s");
        }
        sensor: StandardHost {
            @display("p=160,235;i=maritime/sensor");
        }
        buoy: StandardHost {
            @display("p=340,96;i=maritime/buoy");
        }
}

// Step 2: Add a coastal shore station over Ethernet and introduce the
// structured MarineObservationSource -> MarineObservationGateway ->
// MarineObservationSink application pipeline.
network Step2GatewayToShore extends Step1AcousticLink
{
    submodules:
        shore: StandardHost {
            @display("p=460,80;i=maritime/shore");
        }
    connections:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 1ms; } <--> shore.ethg++;
}

// Step 3: Add a short-range blue-green OpticalRadioMedium alongside the
// acoustic channel for adaptive dual-interface selection and grounded
// radio energy accounting.
network Step3HybridOpticalAcoustic extends Step2GatewayToShore
{
    submodules:
        opticalMedium: OpticalRadioMedium {
            @display("p=320,44;is=s");
        }
}

// Surface gateway host pairing MarineDtnMultiBearerGateway with a local
// BPv7 BundleProtocolAgent and UDP convergence layer.
module TutorialDtnBuoy extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=320,200;is=s");
        }
        terMac: VdeTerMac {
            @display("p=420,200;is=s");
        }
    connections allowunconnected:
        app[0].dtnRequestOut --> agent.producerIn++;
        agent.producerOut++ --> app[0].dtnResultIn;
        app[1].bundleOut --> agent.bundleIn;
        app[0].vdeSocketOut --> terMac.appIn;
        terMac.appOut --> app[0].vdeSocketIn;
}

// Coastal shore host hosting a BPv7 BundleProtocolAgent, UDP convergence
// layer, and MarineDtnObservationSink alongside an ordinary UDP sink.
module TutorialDtnShore extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=320,200;is=s");
        }
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
        app[1].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[1].bundleIn;
}

// Step 4: Replace the simple buoy and shore hosts with DTN-capable nodes
// so observations survive intermittent shore contacts via BPv7 custody
// transfers while still using adaptive optical/acoustic ingress.
network Step4DtnScheduledDelivery
{
    parameters:
        @display("bgb=600,320");
        @figure[airBand](type=rectangle; pos=0,0; size=600,104; fillColor=#eef6fc; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,104; size=600,216; fillColor=#9fd1ec; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,104,600,104; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=70,44;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=185,44;is=s");
        }
        opticalMedium: OpticalRadioMedium {
            @display("p=310,44;is=s");
        }
        sensor: StandardHost {
            @display("p=140,245;i=maritime/sensor");
        }
        buoy: TutorialDtnBuoy {
            @display("p=320,104;i=maritime/buoy");
        }
        shore: TutorialDtnShore {
            @display("p=510,88;i=maritime/shore");
        }
    connections:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 1ms; } <--> shore.ethg++;
}

// Step 5: Attach MaritimeOsgVisualizer with acoustic wavefronts, directional
// blue-green optical beam cones, and amber DTN custody transfer arcs.
network Step5Osg3dVisualization extends Step4DtnScheduledDelivery
{
    submodules:
        visualizer: MaritimeOsgVisualizer {
            @display("p=450,44;is=s");
        }
}
