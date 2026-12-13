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

module AdaptiveSurfaceGateway extends StandardHost
{
    gates:
        input terIn;
        output terOut;
        input satIn;
        output satOut;
    connections allowunconnected:
        terIn --> app[0].vdeSocketIn;
        app[0].vdeSocketOut --> terOut;
        satIn --> app[0].satSocketIn;
        app[0].satSocketOut --> satOut;
}

module AdaptiveVessel extends VdesVessel
{
    gates:
        input terIn;
        output terOut;
        input satIn;
        output satOut;
    connections allowunconnected:
        terIn --> terMac.appIn;
        terMac.appOut --> terOut;
        satIn --> satMac.appIn;
        satMac.appOut --> satOut;
}

module AdaptiveSatellite extends VdesSatellite
{
    gates:
        output groundOut;
    connections allowunconnected:
        satApp.groundOut --> groundOut;
}

module AdaptiveGroundBridge extends StandardHost
{
    gates:
        input groundIn;
    connections allowunconnected:
        groundIn --> app[0].localIn;
}

network AdaptiveObservation
{
    parameters:
        bool recordCapture = default(true);
        @display("bgb=720,440");
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem;
        radioMedium: VdesSatelliteRadioMedium;
        acousticMedium: AcousticRadioMedium;
        opticalMedium: OpticalRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        recorder: MarineBearerRecorder if recordCapture;
        source: StandardHost {
            @display("p=120,310");
        }
        gateway: AdaptiveSurfaceGateway {
            @display("p=285,310");
        }
        vessel: AdaptiveVessel {
            mmsi = 244001001;
            enableTer = true;
            enableSat = true;
            aisProfile = "scripted";
            mobility.initialX = 6378137m;
            @display("p=285,180");
        }
        satellite: AdaptiveSatellite {
            hasSatApp = true;
            mobility.initialX = 6978137m;
            @display("p=455,85");
        }
        baseStation: VdesBaseStation {
            mmsi = 244000001;
            enableTer = true;
            hasTerApp = true;
            mobility.initialX = 6378137m;
            mobility.initialY = 200m;
            @display("p=455,180");
        }
        groundBridge: AdaptiveGroundBridge {
            @display("p=585,85");
        }
        terBridge: StandardHost {
            @display("p=585,180");
        }
        shore: StandardHost {
            @display("p=585,310");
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
