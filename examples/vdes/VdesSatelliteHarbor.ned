// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.vdes;

import inet.common.geometry.common.Wgs84EcefGeographicCoordinateSystem;
import inet.common.scenario.ScenarioManager;
import inet.node.vdes.VdesShoreStation;
import inet.node.vdes.VdesSatellite;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.vdes.VdesSatelliteRadioMedium;

// Combines a satellite and a vessel fleet in Earth-centered coordinates. Add a shore
// station to study simultaneous terrestrial and satellite service.
//
network VdesSatelliteHarbor
{
    parameters:
        int fleetSize = default(3); // Number of vessels in the simulated fleet.
        bool hasShore = default(false); // Include the terrestrial shore station in the satellite scenario.
        int utcEpochSeconds = default(946684800); // Unix time in seconds at simulation time zero for all stations.
    submodules:
        geographicCoordinateSystem: Wgs84EcefGeographicCoordinateSystem;
        scenarioManager: ScenarioManager;
        radioMedium: VdesSatelliteRadioMedium;
        satellite: VdesSatellite {
            utcEpochSeconds = parent.utcEpochSeconds;
            mobility.typename = default("VdesSatelliteTrajectory");
            mobility.trajectory = default(xml("<trajectory><sample time='0' x='6978137' y='0' z='0'/><sample time='240' x='6978137' y='20000' z='0'/></trajectory>"));
            @display("i=maritime/satellite");
        }
        shore: VdesShoreStation if hasShore {
            mmsi = 244000001;
            utcEpochSeconds = parent.utcEpochSeconds;
            enableTer = true;
            mobility.initialX = 6378137m;
            mobility.initialY = 500m;
            @display("i=maritime/coaststation");
        }
        ship[fleetSize]: VdesVessel {
            mmsi = 244001001 + index;
            utcEpochSeconds = parent.utcEpochSeconds;
            enableSat = true;
            mobility.initialX = 6378137m;
            mobility.initialY = index * 120m;
            @display("i=maritime/cargo");
        }
    connections allowunconnected:
}
