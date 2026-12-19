//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5.highway;

import inet.applications.its.sumo.DenmHazardResponseApp;
import inet.applications.its.sumo.IntersectionObservationApp;
import inet.applications.its.sumo.SumoIntersectionStateProvider;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.environment.sumo.SumoPhysicalEnvironment;
import inet.mobility.sumo.SumoScenarioManager;
import inet.node.its.ItsStation;
import inet.node.sumo.SumoNodeManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.showcases.wireless.itsg5.ItsG5LoadStation;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import inet.visualizer.canvas.sumo.SumoRoadNetworkCanvasVisualizer;
import inet.visualizer.canvas.sumo.traffic.SumoTrafficCanvasVisualizer;
import inet.visualizer.canvas.sumo.traffic.SumoTrafficLightCanvasVisualizer;
import inet.visualizer.osg.physicallayer.MediumOsgVisualizer;
import inet.visualizer.osg.physicallayer.TracingObstacleLossOsgVisualizer;
import inet.visualizer.osg.scene.NetworkNodeOsgVisualizer;
import inet.visualizer.osg.sumo.SumoRoadNetworkOsgVisualizer;
import inet.visualizer.osg.sumo.traffic.SumoTrafficLightOsgVisualizer;
import inet.visualizer.osg.sumo.traffic.SumoTrafficOsgVisualizer;

//
// Connected vehicle on the SUMO highway corridor with closed-loop DENM braking
// and optional MAPEM/SPATEM ramp-meter signal observation.
//
module SumoHighwayVehicle extends ItsStation
{
    parameters:
        @display("i=automotive/realistic/vehicle");
        string vehicleId;
        string sumoManagerModule;
        int utcOriginMilliseconds = default(3599500);
        bool hazardResponseEnabled = default(true);
        bool observeRampSignal = default(this.vehicleId == "ramp0" || this.vehicleId == "ramp1" || this.vehicleId == "ramp2");
        mobility.typename = "SumoMobility";
        mobility.vehicleId = this.vehicleId;
        mobility.sumoManagerModule = this.sumoManagerModule;
        mobility.initialX = default(0m);
        mobility.initialY = default(0m);
        mobility.maxSpeed = default(45mps);
        mapemEnabled = true;
        spatemEnabled = true;
        osgModel = default(
            this.vehicleId == "eb_platoon3" || this.vehicleId == "wb_patrol0" ? "3d/automotive/patrol.osgb.(-2.25,0,0).trans" :
            (index % 4 == 0 ? "3d/automotive/crimson.osgb.(-2.25,0,0).trans" :
            (index % 4 == 1 ? "3d/automotive/cobalt.osgb.(-2.25,0,0).trans" :
            (index % 4 == 2 ? "3d/automotive/pearl.osgb.(-2.25,0,0).trans" :
                              "3d/automotive/slate.osgb.(-2.25,0,0).trans"))));
    submodules:
        hazardResponse: DenmHazardResponseApp {
            respondToHazard = parent.hazardResponseEnabled;
        }
        rampObserver: IntersectionObservationApp if observeRampSignal {
            sourceStationId = 101;
            ingressLane = 1;
            egressLane = 2;
            utcOriginMilliseconds = parent.utcOriginMilliseconds;
        }
}

//
// 3D OSG + SUMO European motorway interchange showcasing ETSI ITS-G5 V2X,
// multi-hop rectangular GeoBroadcast DENMs, closed-loop SUMO speed adaptation,
// MAPEM/SPATEM ramp metering, dielectric obstacle loss, and DCC congestion control.
//
network ItsG5Highway
{
    parameters:
        bool backgroundLoadEnabled = default(false);
        int utcOriginMilliseconds = default(3599500);
    submodules:
        coordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 48.1351deg;
            sceneLongitude = 11.5820deg;
            sceneHeading = 90deg;
            sceneBank = 180deg;
        }
        physicalEnvironment: SumoPhysicalEnvironment;
        radioMedium: Ieee80211ScalarRadioMedium;
        sumoManager: SumoScenarioManager;
        nodeManager: SumoNodeManager {
            hostType = default("inet.showcases.wireless.itsg5.highway.SumoHighwayVehicle");
        }
        rampRsu: ItsStation {
            stationId = 101;
            roadsideUnit = true;
            @display("i=automotive/realistic/roadside");
            mapemEnabled = true;
            spatemEnabled = true;
        }
        hazardRsu: ItsStation {
            stationId = 102;
            roadsideUnit = true;
            @display("i=automotive/realistic/roadside");
        }
        rampProvider: SumoIntersectionStateProvider {
            mapemModule = "^.rampRsu.mapem";
            spatemModule = "^.rampRsu.spatem";
            utcOriginMilliseconds = parent.utcOriginMilliseconds;
        }
        backgroundLoad: ItsG5LoadStation if backgroundLoadEnabled;
        sceneVisualizer: SceneCanvasVisualizer;
        roadVisualizer: SumoRoadNetworkCanvasVisualizer;
        trafficVisualizer: SumoTrafficCanvasVisualizer {
            vehicleIcon = default("automotive/realistic/vehicle_s");
        }
        lightVisualizer: SumoTrafficLightCanvasVisualizer;
        roadOsgVisualizer: SumoRoadNetworkOsgVisualizer;
        trafficOsgVisualizer: SumoTrafficOsgVisualizer;
        lightOsgVisualizer: SumoTrafficLightOsgVisualizer;
        networkNodeVisualizer: NetworkNodeOsgVisualizer;
        mediumOsgVisualizer: MediumOsgVisualizer;
        obstacleLossVisualizer: TracingObstacleLossOsgVisualizer;
}
