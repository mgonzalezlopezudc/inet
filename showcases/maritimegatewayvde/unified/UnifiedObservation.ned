// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegatewayvde.unified;

import inet.applications.dtn.BundleProtocolAgent;
import inet.applications.maritimevderecording.MarineBearerRecorder;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.node.vdes.VdesBaseStation;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import inet.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;
import inet.showcases.maritimegatewayvde.adaptive.AdaptiveGroundBridge;
import inet.showcases.maritimegatewayvde.adaptive.AdaptiveSatellite;
import inet.showcases.maritimegatewayvde.adaptive.AdaptiveSurfaceGateway;
import inet.showcases.maritimegatewayvde.adaptive.AdaptiveVessel;

// The same gateway queue can submit to either VDE MAC, UDP or the local bundle agent.
module UnifiedSurfaceGateway extends AdaptiveSurfaceGateway
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=1050,75;i=block/app");
        }
    connections allowunconnected:
        app[0].dtnRequestOut --> agent.producerIn++;
        agent.producerOut++ --> app[0].dtnResultIn;
        app[1].bundleOut --> agent.bundleIn;
}

// Direct UDP and bundle deliveries use separate observation sinks on this host.
module UnifiedShore extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent {
            @display("p=1050,75;i=block/app");
        }
    connections allowunconnected:
        app[1].bundleOut --> agent.bundleIn;
        app[2].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[2].bundleIn;
}

// Adds a scheduled BPv7 path to the adaptive observation comparison.
network UnifiedObservation
{
    parameters:
        @display("bgb=740,440");
        *.mobility.updateDisplayString = false;
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=70,65;is=s");
        }
        radioMedium: VdesSatelliteRadioMedium {
            @display("p=170,65;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=70,175;is=s");
        }
        opticalMedium: OpticalRadioMedium {
            @display("p=170,175;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=270,65;is=s");
        }
        recorder: MarineBearerRecorder {
            @display("p=390,400;is=s");
        }
        dtnRecorder: MarineBearerRecorder {
            @display("p=540,400;is=s");
        }
        source: StandardHost {
            @display("p=95,335;i=maritime/sensor");
        }
        gateway: UnifiedSurfaceGateway {
            @display("p=280,335;i=maritime/buoy");
        }
        vessel: AdaptiveVessel {
            mmsi = 244001001;
            enableTer = true;
            enableSat = true;
            aisProfile = "scripted";
            mobility.initialX = 6378137m;
            @display("p=280,222;i=maritime/cargo");
        }
        satellite: AdaptiveSatellite {
            hasSatApp = true;
            mobility.initialX = 6978137m;
            @display("p=435,72;i=maritime/satellite");
        }
        baseStation: VdesBaseStation {
            mmsi = 244000001;
            enableTer = true;
            hasTerApp = true;
            mobility.initialX = 6378137m;
            mobility.initialY = 200m;
            @display("p=480,215;i=maritime/coaststation");
        }
        groundBridge: AdaptiveGroundBridge {
            @display("p=635,72;i=maritime/bridge");
        }
        terBridge: StandardHost {
            @display("p=635,215;i=maritime/bridge");
        }
        shore: UnifiedShore {
            @display("p=635,335;i=maritime/shore");
        }
    connections allowunconnected:
        gateway.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        groundBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        terBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
        gateway.terOut --> vessel.terIn;
        vessel.terOut --> gateway.terIn;
        gateway.satOut --> vessel.satIn;
        vessel.satOut --> gateway.satIn;
        satellite.groundOut --> groundPath: ned.DelayChannel { delay = 2s; } --> groundBridge.groundIn;
}
