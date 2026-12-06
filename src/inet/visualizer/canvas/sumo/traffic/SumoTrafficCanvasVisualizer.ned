//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

// Draws unbound vehicles and pedestrians with a current SUMO sample.
simple SumoTrafficCanvasVisualizer extends VisualizerBase
{
    parameters:
        bool displayVehicleMarkers = default(true);
        bool displayPedestrianMarkers = default(false);
        string vehicleIcon = default("misc/sumocar"); // Image name, optionally ending in a size suffix such as _s or _l
        string pedestrianIcon = default("misc/sumopedestrian"); // Image name, optionally ending in a size suffix
        string sumoManagerModule = default("^.sumoManager");
        double zIndex = default(-5);
        double pedestrianZIndex = default(this.zIndex + 2); // Above the default signal overlay
        @class(SumoTrafficCanvasVisualizer);
}
