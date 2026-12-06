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

struct INET_API SumoRoadGeometry
{
    enum class EdgeSelection { NORMAL, SURFACES, ALL };
    enum class LaneKind { ROAD, SIDEWALK, CROSSING, WALKING_AREA };

    struct Shape {
        std::string id;
        std::vector<Coord> points;
    };

    struct Lane : Shape {
        LaneKind kind;
        double width; // In meters, used by the surface view for lanes and crossings
        bool hasRightLaneDivider;
    };

    struct DetailedGeometry {
        std::vector<Lane> lanes;
        std::vector<Shape> junctions;
    };

    std::vector<Shape> lanes;
    std::vector<Shape> junctions;

    static SumoRoadGeometry parse(const cXMLElement *network);
    static DetailedGeometry parse(const cXMLElement *network, EdgeSelection selection);
};

} // namespace visualizer
} // namespace inet

#endif
