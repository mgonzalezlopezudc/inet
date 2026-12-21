//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.maritimegatewayvde.adaptive;

import inet.applications.maritimevderecording.MarineBearerRecorder;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.node.vdes.VdesShoreStation;
import inet.node.vdes.VdesSatellite;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.opticalradio.OpticalRadioMedium;
import inet.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;

// Exposes the gateway application's terrestrial and satellite service gates for
// connection to the vessel's two VDE MACs.
//
module AdaptiveSurfaceGateway extends StandardHost
{
    gates:
        input terIn; // Terrestrial VDE service indications from the vessel.
        output terOut; // Terrestrial VDE requests to the vessel.
        input satIn; // Satellite VDE service indications from the vessel.
        output satOut; // Satellite VDE requests to the vessel.
    connections allowunconnected:
        terIn --> app[0].vdeSocketIn;
        app[0].vdeSocketOut --> terOut;
        satIn --> app[0].satSocketIn;
        app[0].satSocketOut --> satOut;
}

// Connects the external gateway application to terrestrial and satellite VDE services on
// the same vessel.
//
module AdaptiveVessel extends VdesVessel
{
    gates:
        input terIn; // Terrestrial VDE requests from the gateway.
        output terOut; // Terrestrial VDE indications to the gateway.
        input satIn; // Satellite VDE requests from the gateway.
        output satOut; // Satellite VDE indications to the gateway.
    connections allowunconnected:
        terIn --> terMac.appIn;
        terMac.appOut --> terOut;
        satIn --> satMac.appIn;
        satMac.appOut --> satOut;
}

// Passes observations delivered by the satellite service to the modeled ground
// connection.
//
module AdaptiveSatellite extends VdesSatellite
{
    gates:
        output groundOut; // Validated observations sent over the ground connection.
    connections allowunconnected:
        satApp.groundOut --> groundOut;
}

// Accepts satellite deliveries over the ground connection and passes them to the local
// forwarding application.
//
module AdaptiveGroundBridge extends StandardHost
{
    gates:
        input groundIn; // Observations arriving from the satellite ground connection.
    connections allowunconnected:
        groundIn --> app[0].localIn;
}

// Compares acoustic and optical ingress with UDP, terrestrial VDE and satellite VDE
// delivery to shore. The satellite path includes a two-second ground link after radio
// delivery.
//
network AdaptiveObservation
{
    parameters:
        bool recordCapture = default(true); // Enable the experiment recorder for event correlation.
        @display("bgb=740,440");
        @figure[spaceBand](type=rectangle; pos=0,0; size=740,128; fillColor=#dcebf7; lineOpacity=0; zIndex=-3);
        @figure[airBand](type=rectangle; pos=0,128; size=470,108; fillColor=#eef6fc; lineOpacity=0; zIndex=-3);
        @figure[oceanBand](type=rectangle; pos=0,236; size=470,204; fillColor=#9fd1ec; lineOpacity=0; zIndex=-3);
        @figure[shoreBand](type=rectangle; pos=470,128; size=270,312; fillColor=#e2e6ea; lineOpacity=0; zIndex=-3);
        @figure[waterline](type=line; points=0,236,470,236; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[coastline](type=line; points=470,128,470,440; lineColor=#7f98ab; lineWidth=2; zIndex=-2);
        @figure[spaceLabel](type=text; pos=14,12; text="LEO Satellite (VDE-SAT)"; color=#103550; zIndex=-1);
        @figure[seaLabel](type=text; pos=14,244; text="Ocean (Acoustic / Optical / Buoy)"; color=#103550; zIndex=-1);
        @figure[shoreLabel](type=text; pos=484,136; text="Coastal Shore & Bridges"; color=#103550; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem {
            @display("p=112,66;is=s");
        }
        radioMedium: VdesSatelliteRadioMedium {
            @display("p=272,66;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=82,182;is=s");
        }
        opticalMedium: OpticalRadioMedium {
            @display("p=182,182;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=688,402;is=s");
        }
        recorder: MarineBearerRecorder if recordCapture {
            @display("p=570,402;is=s");
        }
        source: StandardHost {
            @display("p=105,360;i=maritime/sensor");
        }
        gateway: AdaptiveSurfaceGateway {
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
        baseStation: VdesShoreStation {
            mmsi = 244000001;
            enableTer = true;
            hasTerApp = true;
            mobility.initialX = 6378137m;
            mobility.initialY = 200m;
            @display("p=515,215;i=maritime/coaststation");
        }
        groundBridge: AdaptiveGroundBridge {
            @display("p=635,72;i=maritime/ground_station");
        }
        terBridge: StandardHost {
            @display("p=635,215;i=maritime/bridge");
        }
        shore: StandardHost {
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
