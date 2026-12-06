//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.osg.crossing;

import inet.showcases.mobility.sumo.crossing.SumoPedestrianBeaconCrossing;
import inet.visualizer.osg.scene.NetworkNodeOsgVisualizer;
import inet.visualizer.osg.sumo.SumoRoadNetworkOsgVisualizer;
import inet.visualizer.osg.sumo.traffic.SumoTrafficLightOsgVisualizer;
import inet.visualizer.osg.sumo.traffic.SumoTrafficOsgVisualizer;

network SumoPedestrianBeaconCrossingOsg extends SumoPedestrianBeaconCrossing
{
    submodules:
        roadOsgVisualizer: SumoRoadNetworkOsgVisualizer {
            @display("p=75,95;is=s");
        }
        trafficOsgVisualizer: SumoTrafficOsgVisualizer {
            @display("p=75,135;is=s");
        }
        lightOsgVisualizer: SumoTrafficLightOsgVisualizer {
            @display("p=330,95;is=s");
        }
        networkNodeVisualizer: NetworkNodeOsgVisualizer {
            @display("p=330,135;is=s");
        }
}
