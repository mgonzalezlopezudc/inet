//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

// Draws vehicles with a current SUMO sample and no INET mobility binding.
simple SumoTrafficCanvasVisualizer extends VisualizerBase
{
    parameters:
        bool displayVehicleMarkers = default(true);
        string sumoManagerModule = default("^.sumoManager");
        double zIndex = default(-5);
        @class(SumoTrafficCanvasVisualizer);
}
