// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.vdes;

import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.node.ais.AisVessel;
import inet.node.vdes.VdesShoreStation;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.vdes.VdesRadioMedium;

// Places a VDES fleet and a shore station on one VHF medium. An optional AIS-only vessel
// lets the scenario include legacy channel use.
//
network VdesHarbor
{
    parameters:
        int fleetSize = default(3); // Number of vessels in the simulated fleet.
        bool hasLegacyVessel = default(false); // Add a vessel that uses AIS without the other VDES services.
        @display("bgb=920,480,#3e7891");
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
            @display("p=335,35");
        }
        radioMedium: VdesRadioMedium {
            @display("p=150,35");
        }
        shore: VdesShoreStation {
            mmsi = 244000001;
            @display("p=240,140;i=maritime/coaststation");
        }
        ship[fleetSize]: VdesVessel {
            mmsi = 244001001 + index;
            @display("p=300,295,row,65;i=maritime/cargo");
        }
        legacy: AisVessel if hasLegacyVessel {
            mmsi = 244001900;
            @display("p=195,345;i=maritime/fishing");
        }
}
