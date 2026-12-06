//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

// Draws each controlled SUMO lane movement using its traffic light's linkIndex.
simple SumoTrafficLightCanvasVisualizer extends VisualizerBase
{
    parameters:
        bool displaySignals = default(true);
        bool displaySignalHeads = default(false); // Use compact lights for approaches with a common state
        string sumoManagerModule = default("^.sumoManager");
        xml roadNetwork;
        double zIndex = default(-4);
        @class(SumoTrafficLightCanvasVisualizer);
}
