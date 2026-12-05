//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.dynamic;

import inet.mobility.sumo.SumoScenarioManager;
import inet.node.sumo.SumoNodeManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import inet.visualizer.canvas.sumo.SumoRoadNetworkCanvasVisualizer;

network SumoDynamicVehicles
{
    parameters:
        @display("bgb=1060,190");
    submodules:
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=100,35");
        }
        sumoManager: SumoScenarioManager {
            @display("p=235,35");
        }
        nodeManager: SumoNodeManager {
            hostType = default("inet.showcases.mobility.sumo.dynamic.SumoBroadcastHost");
            @display("p=365,35");
        }
        sceneVisualizer: SceneCanvasVisualizer {
            @display("p=500,35");
        }
        roadVisualizer: SumoRoadNetworkCanvasVisualizer {
            @display("p=635,35");
        }
}
