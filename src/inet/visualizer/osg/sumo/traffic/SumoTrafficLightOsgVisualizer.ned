//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.osg.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

// Draws 3D signal heads and movement indications from SUMO traffic light states.
simple SumoTrafficLightOsgVisualizer extends VisualizerBase
{
    parameters:
        bool displaySignals = default(true);
        string sumoManagerModule = default("^.sumoManager");
        xml roadNetwork; // SUMO .net.xml document
        @class(SumoTrafficLightOsgVisualizer);
}
