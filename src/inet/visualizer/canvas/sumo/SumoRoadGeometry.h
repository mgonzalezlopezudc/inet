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
    struct Shape {
        std::string id;
        std::vector<Coord> points;
    };

    std::vector<Shape> lanes;
    std::vector<Shape> junctions;

    static SumoRoadGeometry parse(const cXMLElement *network, bool includeSpecialEdges = false);
};

} // namespace visualizer
} // namespace inet

#endif
