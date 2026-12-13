//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.osg.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

//
// Draws 3D OSG traffic signal heads and movement arrows from SUMO traffic light states.
//
// Reads signalized `<connection>` elements from `roadNetwork` for controllers
// listed in `trafficLightIds` on ~SumoScenarioManager, and updates their 3D
// indicators from the live `trafficLights` snapshot on each display refresh.
// Single-signal approaches are rendered as roadside 3D signal heads (three-lamp
// poles for vehicles or `WALK`/`WAIT` signs for pedestrian crossings), while
// multi-signal approaches are rendered as 3D movement arrows near the stop line.
//
// @see ~SumoTrafficLightCanvasVisualizer, ~SumoRoadNetworkOsgVisualizer, ~SumoTrafficOsgVisualizer, ~SumoScenarioManager
//
simple SumoTrafficLightOsgVisualizer extends VisualizerBase
{
    parameters:
        bool displaySignals = default(true); // Enables 3D OSG rendering of observed SUMO traffic light signals
        string sumoManagerModule = default("^.sumoManager"); // Module path of the coordinating ~SumoScenarioManager
        xml roadNetwork; // Root `<net>` XML element of the SUMO `.net.xml` document defining signalized connections
        @class(SumoTrafficLightOsgVisualizer);
}
