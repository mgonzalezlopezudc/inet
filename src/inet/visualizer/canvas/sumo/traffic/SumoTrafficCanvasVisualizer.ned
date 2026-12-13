//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

//
// Draws 2D canvas icons for unbound SUMO vehicles and pedestrians.
//
// Reads the current snapshot from ~SumoScenarioManager on each display refresh
// and renders rotated icon markers on `visualizationTargetModule`'s canvas for
// active vehicles and pedestrians that do not have a bound ~SumoMobility or
// ~SumoPedestrianMobility host module, avoiding duplicate icons on equipped
// nodes. Displaying pedestrians requires `observePedestrians = true` on
// ~SumoScenarioManager.
//
// @see ~SumoTrafficOsgVisualizer, ~SumoRoadNetworkCanvasVisualizer, ~SumoTrafficLightCanvasVisualizer, ~SumoScenarioManager
//
simple SumoTrafficCanvasVisualizer extends VisualizerBase
{
    parameters:
        bool displayVehicleMarkers = default(true); // Enables 2D canvas icon markers for unbound active SUMO vehicles
        bool displayPedestrianMarkers = default(false); // Enables 2D canvas icon markers for unbound active SUMO pedestrians
        string vehicleIcon = default("misc/sumocar"); // Image name for unbound vehicles, optionally ending in a size suffix such as `_s` or `_l`
        string pedestrianIcon = default("misc/sumopedestrian"); // Image name for unbound pedestrians, optionally ending in a size suffix
        string sumoManagerModule = default("^.sumoManager"); // Module path of the coordinating ~SumoScenarioManager
        double zIndex = default(-5); // Canvas figure Z-index for the unbound vehicle marker layer
        double pedestrianZIndex = default(this.zIndex + 2); // Canvas figure Z-index for the unbound pedestrian marker layer (defaults above the signal overlay)
        @class(SumoTrafficCanvasVisualizer);
}
