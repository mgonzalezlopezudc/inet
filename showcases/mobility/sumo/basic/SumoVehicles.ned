//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.basic;

import inet.mobility.sumo.SumoScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.AdhocHost;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;
import inet.visualizer.canvas.sumo.SumoRoadNetworkCanvasVisualizer;
import inet.visualizer.canvas.sumo.traffic.SumoTrafficCanvasVisualizer;

network SumoVehicles
{
    parameters:
        @display("bgb=1060,190");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=100,35");
        }
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=235,35");
        }
        sumoManager: SumoScenarioManager {
            @display("p=365,35");
        }
        sceneVisualizer: SceneCanvasVisualizer {
            @display("p=500,35");
        }
        roadVisualizer: SumoRoadNetworkCanvasVisualizer {
            @display("p=635,35");
        }
        trafficVisualizer: SumoTrafficCanvasVisualizer {
            vehicleIcon = default("automotive/realistic/vehicle_s");
            @display("p=770,35");
        }
        lead: AdhocHost {
            @display("i=automotive/realistic/vehicle");
        }
        follow: AdhocHost {
            @display("i=automotive/realistic/vehicle");
        }
}
