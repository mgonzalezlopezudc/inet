// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimecapstone;

import inet.applications.dtn.BundleProtocolAgent;
import inet.applications.ranging.exchange.RuntimeRangePositionEstimator;
import inet.applications.ranging.exchange.SyntheticRangingEndpoint;
import inet.applications.ranging.runtime.RuntimePositionAdapter;
import inet.clock.model.OscillatorBasedClock;
import inet.linklayer.vdes.ter.VdeTerMac;
import inet.mobility.contract.IMobility;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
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

module CapstoneRangingAnchor
{
    parameters:
        @networkNode;
    submodules:
        mobility: <default("StationaryMobility")> like IMobility;
        clock: OscillatorBasedClock;
        radio: GenericRadio;
        endpoint: SyntheticRangingEndpoint;
    connections allowunconnected:
        endpoint.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> endpoint.radioIn;
}

module CapstoneLocalizedRelay extends StandardHost
{
    submodules:
        clock: OscillatorBasedClock {
            @display("p=480,80");
        }
        rangingRadio: GenericRadio {
            @display("p=480,150");
        }
        endpoint: SyntheticRangingEndpoint {
            @display("p=480,220");
        }
        estimator: RuntimeRangePositionEstimator {
            @display("p=480,290");
        }
        positionAdapter: RuntimePositionAdapter {
            @display("p=480,360");
        }
    connections allowunconnected:
        endpoint.radioOut --> rangingRadio.upperLayerIn;
        rangingRadio.upperLayerOut --> endpoint.radioIn;
}

network MaritimeCapstoneLocalizedVbf
{
    parameters:
        bool enable3d = default(false);
        @display("bgb=700,420");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=220,50");
        }
        rangingMedium: AcousticRadioMedium {
            @display("p=360,50");
        }
        visualizer: MaritimeOsgVisualizer if enable3d {
            @display("p=520,50");
        }
        anchorA: CapstoneRangingAnchor {
            @display("p=80,130");
        }
        anchorB: CapstoneRangingAnchor {
            @display("p=160,130");
        }
        anchorC: CapstoneRangingAnchor {
            @display("p=80,210");
        }
        anchorD: CapstoneRangingAnchor {
            @display("p=160,210");
        }
        deepAuv: StandardHost {
            @display("p=120,340");
        }
        relay: CapstoneLocalizedRelay {
            @display("p=350,240");
        }
        buoy: StandardHost {
            @display("p=580,120");
        }
}

network MaritimeCapstoneContention
{
    parameters:
        @display("bgb=700,420");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=80,50");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=240,50");
        }
        srcA: StandardHost {
            @display("p=110,330");
        }
        srcB: StandardHost {
            @display("p=180,350");
        }
        srcC: StandardHost {
            @display("p=250,330");
        }
        relay: StandardHost {
            @display("p=380,220");
        }
        buoy: StandardHost {
            @display("p=560,110");
        }
}
