//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.osg.sumo.traffic;

import inet.visualizer.base.VisualizerBase;

// Draws the latest pose of each unbound SUMO road user as a 3D model.
simple SumoTrafficOsgVisualizer extends VisualizerBase
{
    parameters:
        bool displayVehicleMarkers = default(true);
        bool displayPedestrianMarkers = default(false);
        string sumoManagerModule = default("^.sumoManager");
        @class(SumoTrafficOsgVisualizer);
}
