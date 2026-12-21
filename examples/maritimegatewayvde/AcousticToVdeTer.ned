// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.maritimegatewayvde;

import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.node.vdes.VdesShoreStation;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.vdes.VdesRadioMedium;

// Moves a sensor observation from the acoustic link through a buoy and a ship's
// terrestrial VDE service to a shore endpoint.
//
network AcousticToVdeTer
{
    parameters:
        **.terMac.reuseFreeDataForRac = false;
        @display("bgb=660,310");
        @figure[sky](type=rectangle; pos=0,0; size=660,130; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,130; size=370,90; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,220; size=370,90; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[shoreLand](type=rectangle; pos=370,130; size=290,180; fillColor=#e2e6ea; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,130,370,130; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[coastLine](type=line; points=370,130,370,310; lineColor=#7f98ab; lineWidth=2; zIndex=-2);
        @figure[seaLabel](type=text; pos=14,138; text="Offshore Ocean"; color=#103550; zIndex=-1);
        @figure[shoreLabel](type=text; pos=384,138; text="Coastal Shore"; color=#103550; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
            @display("p=115,44;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=275,44;is=s");
        }
        radioMedium: VdesRadioMedium {
            @display("p=415,44;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=555,44;is=s");
        }
        sensor: StandardHost {
            @display("p=105,260;i=maritime/sensor");
        }
        buoy: StandardHost {
            @display("p=205,175;i=maritime/buoy");
        }
        ship: VdesVessel {
            mmsi = 244001001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            @display("p=295,122;i=maritime/cargo");
        }
        baseStation: VdesShoreStation {
            mmsi = 244000001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            @display("p=420,185;i=maritime/coaststation");
        }
        shoreBridge: StandardHost {
            @display("p=505,185;i=maritime/bridge");
        }
        shore: StandardHost {
            @display("p=600,185;i=maritime/shore");
        }
    connections:
        shoreBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
