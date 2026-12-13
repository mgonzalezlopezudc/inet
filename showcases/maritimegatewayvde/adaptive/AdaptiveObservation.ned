//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.maritimegatewayvde.adaptive;

import inet.applications.maritimevderecording.MarineBearerRecorder;
import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.node.vdes.VdesBaseStation;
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
        @display("bgb=720,440");
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem;
        radioMedium: VdesSatelliteRadioMedium;
        acousticMedium: AcousticRadioMedium;
        opticalMedium: OpticalRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        recorder: MarineBearerRecorder if recordCapture;
        source: StandardHost {
            @display("p=120,310;i=maritime/sensor");
        }
        gateway: AdaptiveSurfaceGateway {
            @display("p=285,310;i=maritime/buoy");
        }
        vessel: AdaptiveVessel {
            mmsi = 244001001;
            enableTer = true;
            enableSat = true;
            aisProfile = "scripted";
            mobility.initialX = 6378137m;
            @display("p=285,180;i=maritime/cargo");
        }
        satellite: AdaptiveSatellite {
            hasSatApp = true;
            mobility.initialX = 6978137m;
            @display("p=455,85;i=maritime/satellite");
        }
        baseStation: VdesBaseStation {
            mmsi = 244000001;
            enableTer = true;
            hasTerApp = true;
            mobility.initialX = 6378137m;
            mobility.initialY = 200m;
            @display("p=455,180;i=maritime/coaststation");
        }
        groundBridge: AdaptiveGroundBridge {
            @display("p=585,85;i=maritime/bridge");
        }
        terBridge: StandardHost {
            @display("p=585,180;i=maritime/bridge");
        }
        shore: StandardHost {
            @display("p=585,310;i=maritime/shore");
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
