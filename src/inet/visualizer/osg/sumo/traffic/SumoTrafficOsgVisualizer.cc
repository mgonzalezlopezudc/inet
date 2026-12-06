//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/osg/sumo/traffic/SumoTrafficOsgVisualizer.h"

#include <vector>

#include <osg/Geode>
#include <osg/Geometry>
#include <osg/ShapeDrawable>

#include "inet/mobility/sumo/SumoScenarioManager.h"
#include "inet/visualizer/osg/util/OsgScene.h"
#include "inet/visualizer/osg/util/OsgUtils.h"

namespace inet {
namespace visualizer {

Define_Module(SumoTrafficOsgVisualizer);

static void addShape(osg::Geode& model, osg::Shape *shape, const osg::Vec4& color)
{
    auto drawable = new osg::ShapeDrawable(shape);
    drawable->setColor(color);
    model.addDrawable(drawable);
}

static void addPanel(osg::Geode& model, const std::vector<osg::Vec3>& corners, const osg::Vec4& color)
{
    auto geometry = new osg::Geometry();
    geometry->setVertexArray(new osg::Vec3Array(corners.begin(), corners.end()));
    osg::Vec3 normal = (corners[1] - corners[0]) ^ (corners[2] - corners[0]);
    normal.normalize();
    auto normals = new osg::Vec3Array();
    normals->push_back(normal);
    geometry->setNormalArray(normals, osg::Array::BIND_OVERALL);
    auto colors = new osg::Vec4Array();
    colors->push_back(color);
    geometry->setColorArray(colors, osg::Array::BIND_OVERALL);
    geometry->addPrimitiveSet(new osg::DrawArrays(GL_TRIANGLE_FAN, 0, corners.size()));
    model.addDrawable(geometry);
}

static osg::Geode *createVehicleModel()
{
    auto model = new osg::Geode();
    const osg::Vec4 red(0.78, 0.07, 0.05, 1);
    const osg::Vec4 trim(0.10, 0.10, 0.11, 1);
    const osg::Vec4 glass(0.20, 0.23, 0.24, 1);
    const osg::Vec4 metal(0.63, 0.65, 0.66, 1);

    // The front bumper is at x = 0 and the wheels touch z = 0.
    const std::vector<osg::Vec3> beltline = {
        {0, -0.63, 0.56}, {0, 0.63, 0.56}, {-0.30, 0.89, 0.56}, {-3.97, 0.89, 0.56},
        {-4.25, 0.64, 0.56}, {-4.25, -0.64, 0.56}, {-3.97, -0.89, 0.56}, {-0.30, -0.89, 0.56}
    };
    const std::vector<osg::Vec3> deck = {
        {-0.15, -0.58, 0.85}, {-0.15, 0.58, 0.85}, {-0.44, 0.80, 0.85}, {-3.82, 0.80, 0.85},
        {-4.08, 0.58, 0.85}, {-4.08, -0.58, 0.85}, {-3.82, -0.80, 0.85}, {-0.44, -0.80, 0.85}
    };
    const osg::Vec3 bodyCenter(-2.125, 0, 0.56);
    const osg::Vec3 lowerOffset(0, 0, -0.29);
    for (size_t i = 0; i < beltline.size(); ++i) {
        size_t next = (i + 1) % beltline.size();
        const osg::Vec3& a = beltline[i];
        const osg::Vec3& b = beltline[next];
        addPanel(*model, {a + (bodyCenter - a) * 0.08 + lowerOffset, b + (bodyCenter - b) * 0.08 + lowerOffset, b, a}, red);
        addPanel(*model, {a, b, deck[next], deck[i]}, red);
    }
    addPanel(*model, deck, red);

    const std::vector<osg::Vec3> windowBase = {
        {-1.02, -0.72, 0.85}, {-1.02, 0.72, 0.85}, {-3.65, 0.72, 0.85}, {-3.65, -0.72, 0.85}
    };
    const std::vector<osg::Vec3> roof = {
        {-1.64, -0.60, 1.38}, {-1.64, 0.60, 1.38}, {-3.10, 0.60, 1.38}, {-3.10, -0.60, 1.38}
    };
    for (size_t i = 0; i < roof.size(); ++i) {
        size_t next = (i + 1) % roof.size();
        addPanel(*model, {windowBase[i], windowBase[next], roof[next], roof[i]}, glass);
    }
    addPanel(*model, roof, red);
    addShape(*model, new osg::Box(osg::Vec3(-0.09, 0, 0.50), 0.17, 0.63, 0.19), trim);
    const osg::Quat axle(osg::PI_2, osg::Vec3(1, 0, 0));
    for (int side : {-1, 1}) {
        addShape(*model, new osg::Box(osg::Vec3(-0.09, side * 0.47, 0.69), 0.13, 0.29, 0.12), osg::Vec4(0.98, 0.94, 0.78, 1));
        addShape(*model, new osg::Box(osg::Vec3(-4.18, side * 0.47, 0.68), 0.14, 0.29, 0.12), osg::Vec4(0.99, 0.32, 0.09, 1));
        addShape(*model, new osg::Box(osg::Vec3(-1.32, side * 0.83, 0.96), 0.20, 0.24, 0.12), red);
        for (double x : {-0.89, -3.35}) {
            auto tire = new osg::Cylinder(osg::Vec3(x, side * 0.80, 0.32), 0.32, 0.29);
            tire->setRotation(axle);
            addShape(*model, tire, trim);
            auto rim = new osg::Cylinder(osg::Vec3(x, side * 0.945, 0.32), 0.19, 0.035);
            rim->setRotation(axle);
            addShape(*model, rim, metal);
            auto hub = new osg::Cylinder(osg::Vec3(x, side * 0.965, 0.32), 0.08, 0.025);
            hub->setRotation(axle);
            addShape(*model, hub, trim);
        }
    }
    return model;
}

static osg::Geode *createPedestrianModel()
{
    auto model = new osg::Geode();
    addShape(*model, new osg::Cylinder(osg::Vec3(0, 0, 0.67), 0.22, 1.28), osg::Vec4(0.77, 0.35, 0.12, 1));
    addShape(*model, new osg::Sphere(osg::Vec3(0.03, 0, 1.48), 0.19), osg::Vec4(0.95, 0.74, 0.49, 1));
    addShape(*model, new osg::Sphere(osg::Vec3(0.20, 0, 1.47), 0.07), osg::Vec4(0.95, 0.74, 0.49, 1));
    return model;
}

void SumoTrafficOsgVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST)
        return;
    bool displayVehicles = par("displayVehicleMarkers");
    bool displayPedestrians = par("displayPedestrianMarkers");
    if (!displayVehicles && !displayPedestrians)
        return;

    manager.reference(this, "sumoManagerModule", true);
    layer = new osg::Group();
    layer->setName("sumoTraffic");
    auto addTrafficLayer = [this](TrafficLayer& traffic, const char *name, osg::Node *model) {
        traffic.group = new osg::Group();
        traffic.group->setName(name);
        traffic.model = model;
        layer->addChild(traffic.group);
    };
    if (displayVehicles)
        addTrafficLayer(vehicles, "vehicles", createVehicleModel());
    if (displayPedestrians)
        addTrafficLayer(pedestrians, "pedestrians", createPedestrianModel());
    osg::TopLevelScene::getSimulationScene(visualizationTargetModule)->addChild(layer);
}

template<typename Samples, typename IsBound>
void SumoTrafficOsgVisualizer::refreshTraffic(const TrafficLayer& traffic, const Samples& samples, IsBound isBound)
{
    for (auto it = traffic.markers.begin(); it != traffic.markers.end();) {
        if (samples.count(it->first) == 0 || isBound(it->first)) {
            traffic.group->removeChild(it->second);
            it = traffic.markers.erase(it);
        }
        else
            ++it;
    }
    for (const auto& [id, sample] : samples) {
        if (isBound(id))
            continue;
        auto& marker = traffic.markers[id];
        if (!marker) {
            marker = new osg::PositionAttitudeTransform();
            marker->setName(id);
            marker->addChild(traffic.model);
            traffic.group->addChild(marker);
        }
        marker->setPosition(osg::toVec3d(sample.position));
        marker->setAttitude(osg::Quat(math::deg2rad(90 - sample.heading), osg::Vec3d(0, 0, 1)));
    }
}

void SumoTrafficOsgVisualizer::refreshDisplay() const
{
    VisualizerBase::refreshDisplay();
    if (!manager)
        return;
    const auto& snapshot = manager->getSnapshot();
    if (vehicles.group)
        refreshTraffic(vehicles, snapshot.vehicles, [this](const std::string& id) { return manager->isVehicleBound(id); });
    if (pedestrians.group)
        refreshTraffic(pedestrians, snapshot.pedestrians.samples, [this](const std::string& id) { return manager->isPedestrianBound(id); });
}

SumoTrafficOsgVisualizer::~SumoTrafficOsgVisualizer()
{
    if (layer && layer->getNumParents() != 0)
        layer->getParent(0)->removeChild(layer);
}

} // namespace visualizer
} // namespace inet
