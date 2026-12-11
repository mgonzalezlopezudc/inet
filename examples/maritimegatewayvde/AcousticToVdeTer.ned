// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.maritimegatewayvde;

import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.node.vdes.VdesBaseStation;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.vdes.VdesRadioMedium;

network AcousticToVdeTer
{
    parameters:
        **.terMac.reuseFreeDataForRac = false;
        @display("bgb=640,280");
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
            @display("p=110,50");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=250,50");
        }
        radioMedium: VdesRadioMedium {
            @display("p=390,50");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=530,50");
        }
        sensor: StandardHost {
            @display("p=100,230");
        }
        buoy: StandardHost {
            @display("p=210,150");
        }
        ship: VdesVessel {
            mmsi = 244001001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            @display("p=270,150");
        }
        baseStation: VdesBaseStation {
            mmsi = 244000001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            @display("p=410,150");
        }
        shoreBridge: StandardHost {
            @display("p=470,150");
        }
        shore: StandardHost {
            @display("p=570,150");
        }
    connections:
        shoreBridge.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
