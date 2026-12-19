//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.awareness;

import inet.applications.its.CamStoppedVehicleDetector;
import inet.applications.its.PerceptionService;
import inet.common.geometry.common.SimpleGeographicCoordinateSystem;
import inet.node.its.ItsStation;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;

// Keep the first two inherited BTP gate pairs for CAM and DENM.
module PerceptionStation extends ItsStation
{
    parameters:
        mapemEnabled = false;
        spatemEnabled = false;
        btp.localPorts = [2001, 2002, 60001, 60002];
    submodules:
        vam: PerceptionService {
            service = "vam";
            stationId = parent.stationId;
        }
        cpm: PerceptionService {
            service = "cpm";
            stationId = parent.stationId;
        }
        detector: CamStoppedVehicleDetector if roadsideUnit;
    connections:
        vam.lowerLayerOut --> btp.upperLayerIn++;
        vam.lowerLayerIn <-- btp.upperLayerOut++;
        cpm.lowerLayerOut --> btp.upperLayerIn++;
        cpm.lowerLayerIn <-- btp.upperLayerOut++;
}

// A pedestrian transmits self-reports while an independent roadside sensor
// samples both the pedestrian and the vehicle advertising via CAM.
network TrafficAwareness
{
    submodules:
        coordinateSystem: SimpleGeographicCoordinateSystem {
            sceneLatitude = 42deg;
            sceneLongitude = -8deg;
        }
        radioMedium: Ieee80211ScalarRadioMedium;
        pedestrian: PerceptionStation {
            stationId = 101;
            @display("i=automotive/realistic/pedestrian");
        }
        roadside: PerceptionStation {
            stationId = 102;
            roadsideUnit = true;
            @display("i=automotive/realistic/roadside");
        }
        vehicle: ItsStation {
            @display("i=automotive/realistic/vehicle");
            stationId = 103;
        }
        receiver: PerceptionStation {
            @display("i=automotive/realistic/vehicle");
            stationId = 104;
        }
}
