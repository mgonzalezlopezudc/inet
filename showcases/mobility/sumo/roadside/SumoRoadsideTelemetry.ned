//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.roadside;

import inet.mobility.sumo.SumoScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.AdhocHost;
import inet.node.sumo.SumoNodeManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.visualizer.canvas.linklayer.DataLinkCanvasVisualizer;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import inet.visualizer.canvas.sumo.SumoRoadNetworkCanvasVisualizer;

network SumoRoadsideTelemetry
{
    parameters:
        @display("bgb=510,225");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=45,23;is=s");
        }
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=115,60;is=s");
        }
        sumoManager: SumoScenarioManager {
            @display("p=185,23;is=s");
        }
        nodeManager: SumoNodeManager {
            hostType = default("inet.showcases.mobility.sumo.dynamic.SumoAdhocHost");
            @display("p=255,60;is=s");
        }
        sceneVisualizer: SceneCanvasVisualizer {
            @display("p=325,23;is=s");
        }
        roadVisualizer: SumoRoadNetworkCanvasVisualizer {
            @display("p=395,60;is=s");
        }
        dataLinkVisualizer: DataLinkCanvasVisualizer {
            @display("p=460,23;is=s");
        }
        roadsideUnit: AdhocHost {
            @display("i=automotive/realistic/roadside");
        }
}
