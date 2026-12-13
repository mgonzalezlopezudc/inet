//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOROADGEOMETRY_H
#define __INET_SUMOROADGEOMETRY_H

#include <string>
#include <vector>

#include "inet/common/geometry/common/Coord.h"

namespace inet {
namespace visualizer {

/**
 * Parsed lane and junction geometry extracted from a SUMO `.net.xml` document.
 */
struct INET_API SumoRoadGeometry
{
    /**
     * Controls which SUMO `<edge>` elements are included when parsing road geometry.
     */
    enum class EdgeSelection {
        NORMAL, ///< Include only ordinary road edges (no crossings, walking areas, or internal edges).
        SURFACES, ///< Include ordinary edges, pedestrian crossings, and walking areas with lane widths.
        ALL ///< Include all edges regardless of `function` attribute.
    };

    /**
     * Classification of a parsed SUMO lane or pedestrian surface.
     */
    enum class LaneKind {
        ROAD, ///< Drivable vehicular lane.
        SIDEWALK, ///< Normal edge lane restricted exclusively to pedestrians.
        CROSSING, ///< Marked pedestrian crossing across a roadway.
        WALKING_AREA ///< Pedestrian waiting or transition polygon at an intersection.
    };

    /**
     * Named polyline or polygon vertex sequence from a SUMO network element.
     */
    struct Shape {
        std::string id; ///< SUMO element identifier.
        std::vector<Coord> points; ///< Ordered 3D vertices in metres (with `z == 0`).
    };

    /**
     * Parsed SUMO lane geometry along with classification, width, and divider flags.
     */
    struct Lane : Shape {
        LaneKind kind; ///< Functional kind of this lane.
        double width; ///< Lane width in metres (populated for `EdgeSelection::SURFACES`, except walking areas).
        bool hasRightLaneDivider; ///< True if an adjacent vehicular lane exists immediately to the right.
    };

    std::vector<Lane> lanes; ///< Parsed lanes in network edge order.
    std::vector<Shape> junctions; ///< Parsed junction boundary polygons (with at least 3 vertices).

    /**
     * Parses lane and junction geometry from a SUMO `<net>` XML root element.
     *
     * @param network Root `<net>` XML element of a SUMO road network document.
     * @param selection Filter specifying which edge functions and width attributes to parse.
     * @return Parsed SumoRoadGeometry containing lanes and junctions.
     */
    static SumoRoadGeometry parse(const cXMLElement *network, EdgeSelection selection = EdgeSelection::NORMAL);
};

} // namespace visualizer
} // namespace inet

#endif
