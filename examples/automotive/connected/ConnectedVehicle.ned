//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.connected;

import inet.applications.its.sumo.DenmHazardResponseApp;
import inet.applications.its.sumo.CooperativeCruiseControl;
import inet.applications.its.sumo.EmergencyBrakeApp;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.common.scenario.ScenarioManager;
import inet.examples.automotive.gateway.GatewayScenario;
import inet.mobility.sumo.SumoScenarioManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.showcases.wireless.itsg5.sumo.SumoItsVehicle;

module BrakeVehicle extends SumoItsVehicle
{
    parameters:
        @display("i=automotive/realistic/vehicle");
        bool brakeSource = default(false);
        bool directResponse = default(false);
        int predecessorId = default(-1);
        sumoManagerModule = "^.^.sumoManager";
    submodules:
        brake: EmergencyBrakeApp if brakeSource;
        cruise: CooperativeCruiseControl if predecessorId >= 0 {
            predecessorId = parent.predecessorId;
        }
        response: DenmHazardResponseApp {
            respondToHazard = parent.directResponse;
            warningSpeed = 0mps;
        }
}

network ConnectedVehicle
{
    parameters:
        bool detailed = default(false);
        bool interruptActuator = default(false);
    submodules:
        coordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 0deg;
            sceneLongitude = 0deg;
            sceneHeading = 90deg;
            sceneBank = 180deg;
        }
        radioMedium: Ieee80211ScalarRadioMedium;
        sumoManager: SumoScenarioManager;
        front: BrakeVehicle { stationId = 10; vehicleId = "front"; brakeSource = true; }
        middle: BrakeVehicle { stationId = 11; vehicleId = "middle"; }
        rear: BrakeVehicle { stationId = 12; vehicleId = "rear"; }
        onboard: GatewayScenario if detailed;
        scenarioManager: ScenarioManager if interruptActuator;
}
