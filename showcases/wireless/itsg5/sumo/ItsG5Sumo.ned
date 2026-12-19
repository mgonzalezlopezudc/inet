//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5.sumo;

import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.mobility.sumo.SumoScenarioManager;
import inet.node.its.ItsStation;
import inet.node.sumo.SumoNodeManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import inet.visualizer.canvas.sumo.SumoRoadNetworkCanvasVisualizer;

module SumoItsVehicle extends ItsStation
{
    parameters:
        @display("i=automotive/realistic/vehicle");
        string vehicleId;
        string sumoManagerModule;
        mobility.typename = "SumoMobility";
        mobility.vehicleId = this.vehicleId;
        mobility.sumoManagerModule = this.sumoManagerModule;
        mobility.initialX = default(0m);
        mobility.initialY = default(0m);
        mobility.maxSpeed = default(20mps);
}

network ItsG5Sumo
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
        nodeManager: SumoNodeManager {
            hostType = default("inet.showcases.wireless.itsg5.sumo.SumoItsVehicle");
        }
        roadside: ItsStation {
            stationId = 100;
            roadsideUnit = true;
            @display("i=automotive/realistic/roadside");
        }
        sceneVisualizer: SceneCanvasVisualizer;
        roadVisualizer: SumoRoadNetworkCanvasVisualizer;
}
