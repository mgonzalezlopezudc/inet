//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.osg.sumo;

import inet.visualizer.base.VisualizerBase;

//
// Draws flat SUMO road surfaces, sidewalks, and crosswalks in the 3D OSG scene.
//
// Parses the SUMO `.net.xml` document specified by `roadNetwork` during
// initialization and adds unlit 3D triangle meshes at `z = 0` for vehicular
// lanes, junction polygons, sidewalks, walking areas, dashed lane dividers, and
// striped pedestrian crossings to `visualizationTargetModule`'s OSG scene. Can
// also load a static 3D `sceneryModel` and configure the OSG camera viewpoint
// via `homeView` or automatic framing of the road network bounds.
//
// @see ~SumoRoadNetworkCanvasVisualizer, ~SumoTrafficOsgVisualizer, ~SumoTrafficLightOsgVisualizer, ~VisualizerBase
//
simple SumoRoadNetworkOsgVisualizer extends VisualizerBase
{
    parameters:
        bool displayRoadNetwork = default(true); // Enables rendering of the SUMO road network in the 3D OSG scene
        xml roadNetwork; // Root `<net>` XML element of the SUMO `.net.xml` document shared with the traffic simulation
        string sceneryModel = default(""); // Optional static 3D OSG model path loaded in the road coordinate system
        string roadColor = default("#666B70"); // Fill color for asphalt road lanes and junctions (OMNeT++ color name or `#RRGGBB` hex string)
        string homeView = default(""); // Initial 3D camera viewpoint as six coordinates (`eyeX eyeY eyeZ targetX targetY targetZ` in metres); empty frames the network automatically
        @class(SumoRoadNetworkOsgVisualizer);
}
