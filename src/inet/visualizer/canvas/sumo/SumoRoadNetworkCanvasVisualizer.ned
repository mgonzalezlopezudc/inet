//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.sumo;

import inet.visualizer.base.VisualizerBase;

//
// Draws SUMO road geometry on the 2D Qtenv canvas in network coordinates.
//
// Parses the SUMO `.net.xml` document specified by `roadNetwork` during
// initialization and renders roads and junctions onto the canvas of
// `visualizationTargetModule` at `zIndex`. When `displayRoadSurfaces` is false,
// draws junction outlines and lane centerlines. When `displayRoadSurfaces` is
// true, renders width-aware asphalt roadways and junctions, paved sidewalks and
// walking areas, dashed lane dividers, and striped pedestrian crossings.
//
// @see ~SumoRoadNetworkOsgVisualizer, ~SumoTrafficCanvasVisualizer, ~SumoTrafficLightCanvasVisualizer, ~VisualizerBase
//
simple SumoRoadNetworkCanvasVisualizer extends VisualizerBase
{
    parameters:
        bool displayRoadNetwork = default(true); // Enables rendering of the SUMO road network on the 2D canvas
        bool displayRoadSurfaces = default(false); // Draws width-aware asphalt roads, sidewalks, walking areas, crossings, and lane dividers instead of centerlines
        xml roadNetwork; // Root `<net>` XML element of the SUMO `.net.xml` document shared with the traffic simulation
        double zIndex = default(-10); // Canvas figure Z-index controlling draw order relative to other layers
        @class(SumoRoadNetworkCanvasVisualizer);
}
