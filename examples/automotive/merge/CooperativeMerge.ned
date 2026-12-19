//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.merge;

import inet.applications.its.sumo.CooperativeMergeApp;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.mobility.sumo.SumoScenarioManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.showcases.wireless.itsg5.sumo.SumoItsVehicle;

module MergeVehicle extends SumoItsVehicle
{
    parameters:
        @display("i=automotive/realistic/vehicle");
        sumoManagerModule = "^.^.sumoManager";
    submodules:
        advice: CooperativeMergeApp;
}

network CooperativeMerge
{
    submodules:
        coordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 0deg;
            sceneLongitude = 0deg;
            sceneHeading = 90deg;
            sceneBank = 180deg;
        }
        radioMedium: Ieee80211ScalarRadioMedium;
        sumoManager: SumoScenarioManager;
        main: MergeVehicle { stationId = 10; vehicleId = "main"; }
        ramp: MergeVehicle { stationId = 11; vehicleId = "ramp"; }
}
