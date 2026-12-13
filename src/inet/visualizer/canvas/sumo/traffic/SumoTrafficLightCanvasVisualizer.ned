//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

//
// Draws SUMO traffic light states on the 2D canvas using each connection's linkIndex.
//
// Reads signalized `<connection>` elements from `roadNetwork` for traffic
// light controllers listed in `trafficLightIds` on ~SumoScenarioManager, and
// updates their visual aspects from the live `trafficLights` snapshot on each
// display refresh. By default, renders colored stop-line-to-exit movement
// arrows. When `displaySignalHeads` is true, approaches with a single common
// signal state render as compact three-lamp vehicle signal heads or `WALK`/`WAIT`
// pedestrian indicators, while multi-signal approaches remain arrows.
//
// @see ~SumoTrafficLightOsgVisualizer, ~SumoRoadNetworkCanvasVisualizer, ~SumoTrafficCanvasVisualizer, ~SumoScenarioManager
//
simple SumoTrafficLightCanvasVisualizer extends VisualizerBase
{
    parameters:
        bool displaySignals = default(true); // Enables 2D canvas rendering of observed SUMO traffic light signals
        bool displaySignalHeads = default(false); // Renders compact three-lamp or `WALK`/`WAIT` signal heads for single-signal approaches instead of arrows
        string sumoManagerModule = default("^.sumoManager"); // Module path of the coordinating ~SumoScenarioManager
        xml roadNetwork; // Root `<net>` XML element of the SUMO `.net.xml` document defining signalized connections
        double zIndex = default(-4); // Canvas figure Z-index controlling draw order relative to road and vehicle layers
        @class(SumoTrafficLightCanvasVisualizer);
}
