//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/base/sumo/SumoRoadGeometry.h"

#include <locale>
#include <sstream>
#include <string_view>

#include "inet/common/XMLUtils.h"

namespace inet {
namespace visualizer {

static bool isPedestrianOnly(const cXMLElement *lane)
{
    cStringTokenizer tokens(opp_nulltoempty(lane->getAttribute("allow")));
    const char *allowedClass = tokens.nextToken();
    return allowedClass != nullptr && strcmp(allowedClass, "pedestrian") == 0 && !tokens.hasMoreTokens();
}

static SumoRoadGeometry::Shape parseShape(const cXMLElement *element, size_t minimumPoints, bool planarOnly)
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
        if (valid && !vertex.eof() && !planarOnly)
            valid = (vertex >> comma >> z) && comma == ',' && vertex.eof();
        if (!valid || !vertex.eof() || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
            throw cRuntimeError("Invalid vertex '%s' in SUMO %s '%s' at %s", token.c_str(),
                element->getTagName(), result.id.c_str(), element->getSourceLocation());
        result.points.emplace_back(x, y, 0);
    }
    if (result.points.size() < minimumPoints && (minimumPoints == 2 || !result.points.empty()))
        throw cRuntimeError("Insufficient vertices in SUMO %s '%s' at %s",
            element->getTagName(), result.id.c_str(), element->getSourceLocation());
    return result;
}

SumoRoadGeometry SumoRoadGeometry::parse(const cXMLElement *network)
{
    auto detailed = parse(network, EdgeSelection::NORMAL);
    SumoRoadGeometry geometry;
    geometry.lanes.reserve(detailed.lanes.size());
    for (auto& lane : detailed.lanes)
        geometry.lanes.push_back({std::move(lane.id), std::move(lane.points)});
    geometry.junctions = std::move(detailed.junctions);
    return geometry;
}

SumoRoadGeometry::DetailedGeometry SumoRoadGeometry::parse(const cXMLElement *network, EdgeSelection selection)
{
    if (network == nullptr || strcmp(network->getTagName(), "net") != 0)
        throw cRuntimeError("Expected a SUMO <net> document");
    DetailedGeometry geometry;
    for (auto edge : network->getChildrenByTagName("edge")) {
        const char *functionAttribute = edge->getAttribute("function");
        std::string_view function = opp_nulltoempty(functionAttribute);
        bool normal = functionAttribute == nullptr || function == "normal";
        bool crossing = function == "crossing";
        bool walkingArea = function == "walkingarea";
        bool pedestrianSurface = selection == EdgeSelection::SURFACES && (crossing || walkingArea);
        if (!normal && !pedestrianSurface && selection != EdgeSelection::ALL)
            continue;
        bool previousWasRoad = false;
        for (auto lane : edge->getChildrenByTagName("lane")) {
            auto kind = crossing ? LaneKind::CROSSING :
                walkingArea ? LaneKind::WALKING_AREA :
                isPedestrianOnly(lane) ? LaneKind::SIDEWALK : LaneKind::ROAD;
            auto shape = parseShape(lane, 2, selection == EdgeSelection::NORMAL);
            double width = 0;
            if (selection == EdgeSelection::SURFACES && !walkingArea) {
                double defaultWidth = crossing ? 4.0 : kind == LaneKind::SIDEWALK ? 2.0 : 3.2;
                width = xmlutils::getAttributeDoubleValue(lane, "width", defaultWidth);
                if (!std::isfinite(width) || width <= 0)
                    throw cRuntimeError("Invalid width for SUMO lane '%s' at %s", shape.id.c_str(), lane->getSourceLocation());
            }
            // SUMO writes lanes in index order, starting at the rightmost lane of each edge.
            bool isRoad = kind == LaneKind::ROAD;
            geometry.lanes.push_back({std::move(shape), kind, width, previousWasRoad && isRoad});
            previousWasRoad = isRoad;
        }
    }
    for (auto junction : network->getChildrenByTagName("junction")) {
        // SUMO can represent a dead end as a two-point cross section.
        bool deadEnd = std::string_view(opp_nulltoempty(junction->getAttribute("type"))) == "dead_end";
        bool planarOnly = selection == EdgeSelection::NORMAL;
        auto shape = parseShape(junction, planarOnly && !deadEnd ? 3 : 0, planarOnly);
        if (shape.points.size() >= 3)
            geometry.junctions.push_back(std::move(shape));
    }
    return geometry;
}

} // namespace visualizer
} // namespace inet
