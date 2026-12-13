//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.osg.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

//
// Draws 3D OSG models for unbound SUMO vehicles and pedestrians.
//
// Reads the current snapshot from ~SumoScenarioManager on each display refresh
// and updates 3D car and pedestrian meshes in `visualizationTargetModule`'s OSG
// scene for active road users that do not have a bound ~SumoMobility or
// ~SumoPedestrianMobility host module. Equipped hosts are skipped to avoid
// overlapping models. Displaying pedestrians requires `observePedestrians = true`
// on ~SumoScenarioManager.
//
// @see ~SumoTrafficCanvasVisualizer, ~SumoRoadNetworkOsgVisualizer, ~SumoTrafficLightOsgVisualizer, ~SumoScenarioManager
//
simple SumoTrafficOsgVisualizer extends VisualizerBase
{
    parameters:
        bool displayVehicleMarkers = default(true); // Enables 3D OSG car models for unbound active SUMO vehicles
        bool displayPedestrianMarkers = default(false); // Enables 3D OSG pedestrian models for unbound active SUMO pedestrians
        string sumoManagerModule = default("^.sumoManager"); // Module path of the coordinating ~SumoScenarioManager
        @class(SumoTrafficOsgVisualizer);
}
