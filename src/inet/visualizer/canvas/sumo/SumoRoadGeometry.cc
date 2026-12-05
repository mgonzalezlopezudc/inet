//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/SumoRoadGeometry.h"

#include <locale>
#include <sstream>

namespace inet {
namespace visualizer {

static SumoRoadGeometry::Shape parseShape(const cXMLElement *element, size_t minimumPoints)
{
    const char *id = element->getAttribute("id");
    const char *shape = element->getAttribute("shape");
    SumoRoadGeometry::Shape result{id ? id : "", {}};
    std::istringstream vertices(shape ? shape : "");
    vertices.imbue(std::locale::classic());
    std::string token;
    while (vertices >> token) {
        std::istringstream vertex(token);
        vertex.imbue(std::locale::classic());
        double x, y, z = 0;
        char comma;
        bool valid = (vertex >> x >> comma >> y) && comma == ',';
        if (valid && !vertex.eof())
            valid = (vertex >> comma >> z) && comma == ',' && vertex.eof();
        if (!valid || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
            throw cRuntimeError("Invalid vertex '%s' in SUMO %s '%s' at %s", token.c_str(),
                element->getTagName(), result.id.c_str(), element->getSourceLocation());
        result.points.emplace_back(x, y, 0);
    }
    if (result.points.size() < minimumPoints)
        throw cRuntimeError("Insufficient vertices in SUMO %s '%s' at %s",
            element->getTagName(), result.id.c_str(), element->getSourceLocation());
    return result;
}

SumoRoadGeometry SumoRoadGeometry::parse(const cXMLElement *network, bool includeSpecialEdges)
{
    if (network == nullptr || strcmp(network->getTagName(), "net") != 0)
        throw cRuntimeError("Expected a SUMO <net> document");
    SumoRoadGeometry geometry;
    for (auto edge : network->getChildrenByTagName("edge")) {
        const char *function = edge->getAttribute("function");
        if (!includeSpecialEdges && function != nullptr && strcmp(function, "normal") != 0)
            continue;
        for (auto lane : edge->getChildrenByTagName("lane"))
            geometry.lanes.push_back(parseShape(lane, 2));
    }
    for (auto junction : network->getChildrenByTagName("junction")) {
        auto shape = parseShape(junction, 0);
        // SUMO may describe a dead end with fewer vertices than an outline needs.
        if (shape.points.size() >= 3)
            geometry.junctions.push_back(std::move(shape));
    }
    return geometry;
}

} // namespace visualizer
} // namespace inet
