//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.osg.sumo;

import inet.visualizer.base.VisualizerBase;

// Draws flat SUMO roads, sidewalks and crossings on the Qtenv 3D scene.
simple SumoRoadNetworkOsgVisualizer extends VisualizerBase
{
    parameters:
        bool displayRoadNetwork = default(true);
        xml roadNetwork; // SUMO .net.xml document
        @class(SumoRoadNetworkOsgVisualizer);
}
