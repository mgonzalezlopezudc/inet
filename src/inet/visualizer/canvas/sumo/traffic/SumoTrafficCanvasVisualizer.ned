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
        string sumoManagerModule = default("^.sumoManager");
        double zIndex = default(-5);
        double pedestrianZIndex = default(this.zIndex + 2); // Above the default signal overlay
        @class(SumoTrafficCanvasVisualizer);
}
