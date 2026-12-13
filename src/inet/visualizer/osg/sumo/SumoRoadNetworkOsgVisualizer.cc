//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/osg/sumo/SumoRoadNetworkOsgVisualizer.h"

#include <algorithm>
#include <osg/Geode>
#include <osg/Geometry>
#include <osg/PolygonOffset>
#include <osgDB/ReadFile>
#include <osgUtil/Tessellator>

#include "inet/visualizer/base/sumo/SumoRoadGeometry.h"
#include "inet/visualizer/osg/util/OsgScene.h"

namespace inet {
namespace visualizer {

Define_Module(SumoRoadNetworkOsgVisualizer);

static void appendTriangle(osg::Vec3Array& vertices, const Coord& a, const Coord& b, const Coord& c)
{
    vertices.push_back(osg::Vec3(a.x, a.y, 0));
    vertices.push_back(osg::Vec3(b.x, b.y, 0));
    vertices.push_back(osg::Vec3(c.x, c.y, 0));
}

static void appendStripSegment(osg::Vec3Array& vertices, const Coord& start, const Coord& end, const Coord& normal, double halfWidth)
{
    auto side = normal * halfWidth;
    appendTriangle(vertices, start - side, start + side, end - side);
    appendTriangle(vertices, start + side, end + side, end - side);
}

static void appendRibbon(osg::Vec3Array& vertices, const std::vector<Coord>& points, double width, double offset = 0)
{
    Coord previousNormal = Coord::ZERO;
    for (size_t i = 1; i < points.size(); ++i) {
        const auto& start = points[i - 1];
        const auto& end = points[i];
        auto segment = end - start;
        auto normal = Coord(segment.y, -segment.x, 0) / segment.length();
        double left = offset - width / 2;
        double right = offset + width / 2;
        if (i > 1 && normal != previousNormal) {
            // Close the outside of the bend without extending to a miter point.
            if (offset == 0) {
                double turn = previousNormal.x * normal.y - previousNormal.y * normal.x;
                double side = turn > 0 ? right : left;
                appendTriangle(vertices, start, start + previousNormal * side, start + normal * side);
            }
            else {
                appendTriangle(vertices, start + previousNormal * left, start + previousNormal * right, start + normal * left);
                appendTriangle(vertices, start + previousNormal * right, start + normal * right, start + normal * left);
            }
        }
        appendStripSegment(vertices, start + normal * offset, end + normal * offset, normal, width / 2);
        previousNormal = normal;
    }
}

static void appendCrosswalk(osg::Vec3Array& vertices, const std::vector<Coord>& points, double width)
{
    constexpr double STRIPE_WIDTH = 0.5;
    constexpr double STRIPE_PITCH = 1;
    double distanceToStripe = STRIPE_WIDTH / 2;
    for (size_t i = 1; i < points.size(); ++i) {
        auto segment = points[i] - points[i - 1];
        double length = segment.length();
        auto direction = segment / length;
        auto normal = Coord(direction.y, -direction.x, 0);
        for (; distanceToStripe < length; distanceToStripe += STRIPE_PITCH) {
            auto start = points[i - 1] + direction * std::max(0.0, distanceToStripe - STRIPE_WIDTH / 2);
            auto end = points[i - 1] + direction * std::min(length, distanceToStripe + STRIPE_WIDTH / 2);
            appendStripSegment(vertices, start, end, normal, width / 2);
        }
        distanceToStripe -= length;
    }
}

static void addGeometry(osg::Geode& layer, osg::Vec3Array *vertices, GLenum primitive, const osg::Vec4& color, const char *name)
{
    auto geometry = new osg::Geometry();
    geometry->setName(name);
    geometry->setVertexArray(vertices);
    auto colors = new osg::Vec4Array();
    colors->push_back(color);
    geometry->setColorArray(colors, osg::Array::BIND_OVERALL);
    geometry->addPrimitiveSet(new osg::DrawArrays(primitive, 0, vertices->size()));
    if (primitive == GL_POLYGON) {
        osgUtil::Tessellator tessellator;
        tessellator.setTessellationNormal(osg::Vec3(0, 0, 1));
        tessellator.retessellatePolygons(*geometry);
    }
    layer.addDrawable(geometry);
}

static void addPolygon(osg::Geode& layer, const SumoRoadGeometry::Shape& shape, const osg::Vec4& color)
{
    auto points = shape.points;
    points.erase(std::unique(points.begin(), points.end()), points.end());
    if (points.size() > 1 && points.front() == points.back())
        points.pop_back();
    if (points.size() < 3)
        return;
    double doubleArea = 0;
    const auto& origin = points.front();
    for (size_t i = 2; i < points.size(); ++i) {
        auto a = points[i - 1] - origin;
        auto b = points[i] - origin;
        doubleArea += a.x * b.y - a.y * b.x;
    }
    if (doubleArea == 0)
        return;
    auto vertices = new osg::Vec3Array();
    for (const auto& point : points)
        vertices->push_back(osg::Vec3(point.x, point.y, 0));
    addGeometry(layer, vertices, GL_POLYGON, color, shape.id.c_str());
}

static osg::Geode *addSurface(osg::Group& layer, const char *name, float depthBias)
{
    auto surface = new osg::Geode();
    surface->setName(name);
    auto state = surface->getOrCreateStateSet();
    state->setMode(GL_LIGHTING, osg::StateAttribute::OFF);
    state->setMode(GL_DEPTH_TEST, osg::StateAttribute::ON);
    state->setAttributeAndModes(new osg::PolygonOffset(depthBias, depthBias), osg::StateAttribute::ON);
    layer.addChild(surface);
    return surface;
}

void SumoRoadNetworkOsgVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displayRoadNetwork").boolValue())
        return;

    using LaneKind = SumoRoadGeometry::LaneKind;
    auto geometry = SumoRoadGeometry::parse(par("roadNetwork").xmlValue(), SumoRoadGeometry::EdgeSelection::SURFACES);
    layer = new osg::Group();
    layer->setName("sumoRoadNetwork");
    auto roads = addSurface(*layer, "roads", 0);
    auto paving = addSurface(*layer, "paving", -1);
    auto markings = addSurface(*layer, "markings", -2);
    auto color = cFigure::Color(par("roadColor").stringValue());
    const osg::Vec4 asphalt(color.red / 255.0, color.green / 255.0, color.blue / 255.0, 1);
    const osg::Vec4 sidewalk(0.76, 0.79, 0.77, 1);
    const osg::Vec4 paint(0.96, 0.96, 0.92, 1);
    for (const auto& junction : geometry.junctions)
        addPolygon(*roads, junction, asphalt);
    for (const auto& lane : geometry.lanes) {
        if (lane.kind == LaneKind::WALKING_AREA) {
            addPolygon(*paving, lane, sidewalk);
            continue;
        }
        auto points = lane.points;
        points.erase(std::unique(points.begin(), points.end()), points.end());
        if (points.size() < 2)
            continue;
        if (lane.kind == LaneKind::CROSSING) {
            osg::ref_ptr<osg::Vec3Array> stripes = new osg::Vec3Array();
            appendCrosswalk(*stripes, points, lane.width);
            if (!stripes->empty())
                addGeometry(*markings, stripes.get(), GL_TRIANGLES, paint, lane.id.c_str());
        }
        else {
            auto ribbon = new osg::Vec3Array();
            appendRibbon(*ribbon, points, lane.width);
            bool isSidewalk = lane.kind == LaneKind::SIDEWALK;
            addGeometry(isSidewalk ? *paving : *roads, ribbon, GL_TRIANGLES, isSidewalk ? sidewalk : asphalt, lane.id.c_str());
            if (lane.hasRightLaneDivider) {
                auto divider = new osg::Vec3Array();
                appendRibbon(*divider, points, 0.15, lane.width / 2);
                addGeometry(*markings, divider, GL_TRIANGLES, paint, lane.id.c_str());
            }
        }
    }
    // Frame the road alone, even when the scenery includes a distant skyline.
    const auto bounds = layer->getBound();
    const char *model = par("sceneryModel");
    if (*model) {
        auto scenery = osgDB::readRefNodeFile(resolveResourcePath(model));
        if (!scenery)
            throw cRuntimeError("Cannot load SUMO scenery model '%s'", model);
        layer->addChild(scenery);
    }
    osg::TopLevelScene::getSimulationScene(visualizationTargetModule)->addChild(layer);
    auto canvas = visualizationTargetModule->getOsgCanvas();
    auto view = cStringTokenizer(par("homeView").stringValue()).asDoubleVector();
    if (!view.empty()) {
        if (view.size() != 6 || (view[0] == view[3] && view[1] == view[4]) ||
            !std::all_of(view.begin(), view.end(), [](double value) { return std::isfinite(value); }))
            throw cRuntimeError("homeView requires six finite coordinates and a nonvertical viewing direction");
        canvas->setGenericViewpoint(cOsgCanvas::Viewpoint(
            cOsgCanvas::Vec3d(view[0], view[1], view[2]), cOsgCanvas::Vec3d(view[3], view[4], view[5]), cOsgCanvas::Vec3d(0, 0, 1)));
    }
    else if (!canvas->getGenericViewpoint().valid && bounds.radius() > 0) {
        // The default terrain home can look edge-on at a flat road network.
        const auto& center = bounds.center();
        double radius = bounds.radius();
        canvas->setGenericViewpoint(cOsgCanvas::Viewpoint(
            cOsgCanvas::Vec3d(center.x() + 0.6 * radius, center.y() - 2.8 * radius, center.z() + 2.8 * radius),
            cOsgCanvas::Vec3d(center.x(), center.y(), center.z()), cOsgCanvas::Vec3d(0, 0, 1)));
    }
}

SumoRoadNetworkOsgVisualizer::~SumoRoadNetworkOsgVisualizer()
{
    if (layer && layer->getNumParents() != 0)
        layer->getParent(0)->removeChild(layer);
}

} // namespace visualizer
} // namespace inet
