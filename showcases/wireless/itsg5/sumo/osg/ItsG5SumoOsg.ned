//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5.sumo.osg;

import inet.showcases.wireless.itsg5.sumo.ItsG5Intersection;
import inet.showcases.wireless.itsg5.sumo.ItsG5Sumo;
import inet.environment.sumo.SumoPhysicalEnvironment;
import inet.visualizer.osg.scene.NetworkNodeOsgVisualizer;
import inet.visualizer.osg.sumo.SumoRoadNetworkOsgVisualizer;
import inet.visualizer.osg.sumo.traffic.SumoTrafficLightOsgVisualizer;

network ItsG5SumoOsg extends ItsG5Sumo
{
    submodules:
        physicalEnvironment: SumoPhysicalEnvironment;
        roadOsgVisualizer: SumoRoadNetworkOsgVisualizer;
        networkNodeVisualizer: NetworkNodeOsgVisualizer;
}

network ItsG5IntersectionOsg extends ItsG5Intersection
{
    submodules:
        physicalEnvironment: SumoPhysicalEnvironment;
        roadOsgVisualizer: SumoRoadNetworkOsgVisualizer;
        networkNodeVisualizer: NetworkNodeOsgVisualizer;
        lightOsgVisualizer: SumoTrafficLightOsgVisualizer;
}
