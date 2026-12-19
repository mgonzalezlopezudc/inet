//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.vdes.constellation;

import inet.applications.dtn.BundleProtocolAgent;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.node.vdes.VdesSatellite;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;
import inet.visualizer.osg.scene.VdesOsgVisualizer;

// Satellite forwarding validated observations to a ground DTN relay.
module ConstellationSatellite extends VdesSatellite
{
    gates:
        output groundOut; // Validated observations sent to the ground DTN ingress.
    connections allowunconnected:
        satApp.groundOut --> groundOut;
}

// Ground station hosting a BPv7 BundleProtocolAgent and UDP CLA that buffers
// satellite-downlinked observations for scheduled delivery to shore.
module ConstellationGroundRelay extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent;
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
}

// Coastal shore host hosting a BPv7 BundleProtocolAgent and MarineDtnObservationSink.
module ConstellationShore extends StandardHost
{
    submodules:
        agent: BundleProtocolAgent;
    connections allowunconnected:
        app[0].bundleOut --> agent.bundleIn;
        app[1].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[1].bundleIn;
}

// Two-satellite LEO VDE-SAT constellation demonstrating pass handover (sat[0] -> sat[1]),
// multi-satellite 3D VDE-SAT arcs in VdesOsgVisualizer, and BPv7 DTN store-and-forward
// delivery to shore.
network VdesConstellationDtn
{
    parameters:
        int utcEpochSeconds = default(946684800);
        bool enable3d = default(false);
        @display("bgb=700,360");
        @figure[spaceBand](type=rectangle; pos=0,0; size=700,120; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,120; size=700,240; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,120,700,120; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=80,50;is=s");
        }
        radioMedium: VdesSatelliteRadioMedium {
            @display("p=200,50;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=600,300;is=s");
        }
        visualizer: VdesOsgVisualizer if enable3d {
            @display("p=320,50;is=s");
        }
        sat[2]: VdesSatellite {
            utcEpochSeconds = parent.utcEpochSeconds;
            hasSatApp = true;
            mobility.typename = "VdesSatelliteTrajectory";
            @display("p=380,60,r,140;i=maritime/satellite");
        }
        ship[2]: VdesVessel {
            mmsi = 244001001 + index;
            utcEpochSeconds = parent.utcEpochSeconds;
            enableSat = true;
            hasSatApp = true;
            aisProfile = "scripted";
            mobility.initialX = 6378137m;
            mobility.initialY = index * 120m;
            @display("p=180,220,r,120;i=maritime/cargo");
        }
        groundRelay: ConstellationGroundRelay {
            @display("p=480,220;i=maritime/coaststation");
        }
        shore: ConstellationShore {
            @display("p=620,220;i=maritime/shore");
        }
    connections allowunconnected:
        groundRelay.ethg++ <--> EthernetLink { datarate = 100Mbps; delay = 1ms; } <--> shore.ethg++;
}
