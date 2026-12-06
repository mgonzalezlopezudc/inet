//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.sumo;

import inet.visualizer.base.VisualizerBase;

// Draws SUMO roads and junctions in Cartesian network coordinates.
simple SumoRoadNetworkCanvasVisualizer extends VisualizerBase
{
    parameters:
        bool displayRoadNetwork = default(true);
        bool displayRoadSurfaces = default(false); // Draw width-aware roads, sidewalks and crossings instead of centerlines
        xml roadNetwork; // SUMO .net.xml document shared with the traffic simulation
        double zIndex = default(-10);
        @class(SumoRoadNetworkCanvasVisualizer);
}
