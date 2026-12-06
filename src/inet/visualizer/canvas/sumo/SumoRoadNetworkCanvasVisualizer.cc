//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/SumoRoadNetworkCanvasVisualizer.h"

#include <algorithm>

#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/visualizer/canvas/sumo/SumoRoadGeometry.h"

namespace inet {
namespace visualizer {

Define_Module(SumoRoadNetworkCanvasVisualizer);

static std::vector<cFigure::Point> getCanvasPoints(const std::vector<Coord>& points)
{
    std::vector<cFigure::Point> result;
    result.reserve(points.size());
    for (const auto& point : points)
        result.emplace_back(point.x, point.y);
    return result;
}

static Coord getRightNormal(const Coord& segment)
{
    return Coord(segment.y, -segment.x, 0) / segment.length();
}

static std::vector<Coord> getRightBoundary(const std::vector<Coord>& points, double halfWidth)
{
    std::vector<Coord> boundary;
    auto incomingNormal = getRightNormal(points[1] - points[0]);
    boundary.push_back(points[0] + incomingNormal * halfWidth);
    for (size_t i = 1; i + 1 < points.size(); ++i) {
        auto outgoingNormal = getRightNormal(points[i + 1] - points[i]);
        double miterFactor = 1 + incomingNormal * outgoingNormal;
        if (miterFactor >= 0.5)
            boundary.push_back(points[i] + (incomingNormal + outgoingNormal) * (halfWidth / miterFactor));
        else {
            // Bevel sharp turns to keep the marking close to the lane.
            boundary.push_back(points[i] + incomingNormal * halfWidth);
            boundary.push_back(points[i] + outgoingNormal * halfWidth);
        }
        incomingNormal = outgoingNormal;
    }
    boundary.push_back(points.back() + incomingNormal * halfWidth);
    return boundary;
}

static void drawCrossing(cGroupFigure *layer, const SumoRoadGeometry::Lane& lane, const std::vector<Coord>& points,
        cFigure::Color color, const char *tags)
{
    constexpr double STRIPE_WIDTH = 0.5; // along the direction of walking, in meters
    constexpr double STRIPE_PITCH = 1.0;
    auto stripes = new cPathFigure(lane.id.c_str());
    stripes->setLineColor(color);
    stripes->setLineWidth(STRIPE_WIDTH);
    stripes->setZoomLineWidth(true);
    stripes->setCapStyle(cFigure::CAP_BUTT);
    stripes->setTags(tags);
    double distanceToStripe = STRIPE_WIDTH / 2;
    for (size_t i = 1; i < points.size(); ++i) {
        auto segment = points[i] - points[i - 1];
        double length = segment.length();
        auto halfStripe = getRightNormal(segment) * (lane.width / 2);
        for (; distanceToStripe < length; distanceToStripe += STRIPE_PITCH) {
            auto center = points[i - 1] + segment * (distanceToStripe / length);
            stripes->addMoveTo(center.x - halfStripe.x, center.y - halfStripe.y);
            stripes->addLineTo(center.x + halfStripe.x, center.y + halfStripe.y);
        }
        distanceToStripe -= length;
    }
    layer->addFigure(stripes);
}

static void drawRoadSurfaces(cGroupFigure *layer, const SumoRoadGeometry& geometry, const char *tags)
{
    using LaneKind = SumoRoadGeometry::LaneKind;
    const cFigure::Color ASPHALT(101, 105, 108);
    const cFigure::Color PAVING(194, 198, 195);
    const cFigure::Color PAINT(245, 244, 234);
    auto surfaces = new cGroupFigure("surfaces");
    auto sidewalks = new cGroupFigure("sidewalks");
    auto markings = new cGroupFigure("markings");
    layer->addFigure(surfaces);
    layer->addFigure(sidewalks);
    layer->addFigure(markings);

    auto fillPolygon = [tags](cGroupFigure *group, const SumoRoadGeometry::Shape& shape, cFigure::Color color) {
        auto polygon = new cPolygonFigure(shape.id.c_str());
        polygon->setPoints(getCanvasPoints(shape.points));
        polygon->setOutlined(false);
        polygon->setFilled(true);
        polygon->setFillColor(color);
        polygon->setTags(tags);
        group->addFigure(polygon);
    };
    auto drawLine = [tags](cGroupFigure *group, const char *name, const std::vector<Coord>& points, double width,
                            cFigure::Color color, cFigure::LineStyle style) {
        auto line = new cPolylineFigure(name);
        line->setPoints(getCanvasPoints(points));
        line->setLineColor(color);
        line->setLineWidth(width);
        line->setLineStyle(style);
        line->setCapStyle(cFigure::CAP_BUTT);
        line->setJoinStyle(cFigure::JOIN_ROUND);
        line->setZoomLineWidth(true);
        line->setTags(tags);
        group->addFigure(line);
    };
    for (const auto& junction : geometry.junctions)
        fillPolygon(surfaces, junction, ASPHALT);
    for (const auto& lane : geometry.lanes) {
        if (lane.kind == LaneKind::WALKING_AREA) {
            if (lane.points.size() >= 3)
                fillPolygon(sidewalks, lane, PAVING);
            continue;
        }
        auto points = lane.points;
        points.erase(std::unique(points.begin(), points.end()), points.end());
        if (points.size() < 2)
            continue;
        if (lane.kind == LaneKind::CROSSING)
            drawCrossing(markings, lane, points, PAINT, tags);
        else if (lane.kind == LaneKind::SIDEWALK)
            drawLine(sidewalks, lane.id.c_str(), points, lane.width, PAVING, cFigure::LINE_SOLID);
        else {
            drawLine(surfaces, lane.id.c_str(), points, lane.width, ASPHALT, cFigure::LINE_SOLID);
            if (lane.hasRightLaneDivider)
                drawLine(markings, lane.id.c_str(), getRightBoundary(points, lane.width / 2), 0.15, PAINT,
                    cFigure::LINE_DASHED);
        }
    }
}

void SumoRoadNetworkCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displayRoadNetwork").boolValue())
        return;

    using EdgeSelection = SumoRoadGeometry::EdgeSelection;
    bool displayRoadSurfaces = par("displayRoadSurfaces");
    auto geometry = SumoRoadGeometry::parse(par("roadNetwork").xmlValue(),
        displayRoadSurfaces ? EdgeSelection::SURFACES : EdgeSelection::NORMAL);
    auto canvas = visualizationTargetModule->getCanvas();
    auto projection = CanvasProjection::getCanvasProjection(canvas);
    auto layer = new cGroupFigure("sumoRoadNetwork");
    layer->setZIndex(par("zIndex"));
    canvas->addFigure(layer);
    if (displayRoadSurfaces) {
        // SUMO geometry is Cartesian. Transform the entire layer so the pen widths
        // in meters follow the view's rotation, scale, and translation.
        auto origin = projection->computeCanvasPoint(Coord::ZERO, false);
        auto xAxis = projection->computeCanvasPoint(Coord(1, 0, 0), false) - origin;
        auto yAxis = projection->computeCanvasPoint(Coord(0, 1, 0), false) - origin;
        layer->setTransform(cFigure::Transform(xAxis.x, xAxis.y, yAxis.x, yAxis.y, origin.x, origin.y));
        drawRoadSurfaces(layer, geometry, tags);
        return;
    }
    auto project = [projection](const SumoRoadGeometry::Shape& shape) {
        std::vector<cFigure::Point> points;
        for (const auto& point : shape.points)
            points.push_back(projection->computeCanvasPoint(point));
        return points;
    };
    for (const auto& shape : geometry.junctions) {
        auto figure = new cPolygonFigure(shape.id.c_str());
        figure->setPoints(project(shape));
        figure->setLineColor(cFigure::Color("gray"));
        figure->setTags(tags);
        layer->addFigure(figure);
    }
    for (const auto& shape : geometry.lanes) {
        auto figure = new cPolylineFigure(shape.id.c_str());
        figure->setPoints(project(shape));
        figure->setLineColor(cFigure::Color("dimgray"));
        figure->setTags(tags);
        layer->addFigure(figure);
    }
}

} // namespace visualizer
} // namespace inet
