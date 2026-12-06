//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/osg/sumo/traffic/SumoTrafficLightOsgVisualizer.h"

#include <algorithm>
#include <cmath>
#include <osg/Geode>
#include <osg/PositionAttitudeTransform>

#include "inet/mobility/sumo/SumoScenarioManager.h"
#include "inet/visualizer/osg/util/OsgScene.h"
#include "inet/visualizer/osg/util/OsgUtils.h"

namespace inet {
namespace visualizer {

Define_Module(SumoTrafficLightOsgVisualizer);

static const osg::Vec4 INACTIVE_COLOR(0.26, 0.32, 0.35, 1);
static const osg::Vec4 HOUSING_COLOR(0.12, 0.16, 0.18, 1);

static osg::Vec4 getSignalColor(char state)
{
    switch (getSumoSignalAspect(state)) {
        case SumoSignalAspect::STOP:
            return osg::Vec4(0.94, 0.14, 0.12, 1);
        case SumoSignalAspect::CAUTION:
            return osg::Vec4(1, 0.64, 0.13, 1);
        case SumoSignalAspect::GO:
            return state == 'g' ? osg::Vec4(0.64, 0.80, 0.19, 1) : osg::Vec4(0.20, 0.87, 0.45, 1);
        default:
            return INACTIVE_COLOR;
    }
}

static osg::ShapeDrawable *addShape(osg::Geode& geode, osg::Shape *shape, const osg::Vec4& color, bool indicator = false)
{
    auto drawable = new osg::ShapeDrawable(shape);
    drawable->setColor(color);
    if (indicator) {
        drawable->setDataVariance(osg::Object::DYNAMIC);
        drawable->setUseDisplayList(false);
    }
    geode.addDrawable(drawable);
    return drawable;
}

static osg::PositionAttitudeTransform *addSignalTransform(osg::Group& layer, const std::string& name, const Coord& position, const Coord& direction)
{
    auto transform = new osg::PositionAttitudeTransform();
    transform->setName(name);
    transform->setPosition(osg::toVec3d(position));
    transform->setAttitude(osg::Quat(std::atan2(direction.y, direction.x), osg::Vec3d(0, 0, 1)));
    layer.addChild(transform);
    return transform;
}

void SumoTrafficLightOsgVisualizer::addHead(Signal& signal)
{
    auto transform = addSignalTransform(*layer, signal.incomingLane + " to " + signal.outgoingLane, signal.headPosition, signal.direction);
    auto model = new osg::Geode();
    transform->addChild(model);
    double height = signal.isPedestrian ? 1.8 : 2.8;
    addShape(*model, new osg::Cylinder(osg::Vec3(0, 0, height / 2), 0.055, height), HOUSING_COLOR);
    if (signal.isPedestrian) {
        addShape(*model, new osg::Box(osg::Vec3(0, 0, height), 0.18, 0.88, 0.40), HOUSING_COLOR);
        signal.indicators.emplace_back(addShape(*model, new osg::Box(osg::Vec3(-0.09, 0, height), 0.02, 0.79, 0.32), INACTIVE_COLOR, true));
        signal.label = new osgText::Text();
        signal.label->setCharacterSize(0.20);
        signal.label->setAlignment(osgText::Text::CENTER_CENTER);
        signal.label->setAxisAlignment(osgText::Text::REVERSED_YZ_PLANE);
        signal.label->setPosition(osg::Vec3(-0.103, 0, height));
        signal.label->setText("-");
        signal.label->setDataVariance(osg::Object::DYNAMIC);
        model->addDrawable(signal.label);
    }
    else {
        addShape(*model, new osg::Box(osg::Vec3(0, 0, height), 0.25, 0.36, 0.86), HOUSING_COLOR);
        for (int i = 0; i < 3; ++i)
            signal.indicators.emplace_back(addShape(*model, new osg::Sphere(osg::Vec3(-0.125, 0, height + 0.25 - i * 0.25), 0.105), INACTIVE_COLOR, true));
    }
}

void SumoTrafficLightOsgVisualizer::addArrow(Signal& signal)
{
    auto direction = signal.end - signal.start;
    if (direction == Coord::ZERO)
        direction = signal.direction;
    auto transform = addSignalTransform(*layer, signal.incomingLane + " to " + signal.outgoingLane, signal.end + Coord(0, 0, 0.18), direction);
    auto model = new osg::Geode();
    transform->addChild(model);
    signal.indicators.emplace_back(addShape(*model, new osg::Box(osg::Vec3(-1.05, 0, 0), 1.4, 0.20, 0.07), INACTIVE_COLOR, true));
    auto point = new osg::Cone(osg::Vec3(-0.35, 0, 0), 0.25, 0.56);
    point->setRotation(osg::Quat(math::deg2rad(90), osg::Vec3d(0, 1, 0)));
    signal.indicators.emplace_back(addShape(*model, point, INACTIVE_COLOR, true));
}

void SumoTrafficLightOsgVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displaySignals").boolValue())
        return;

    manager.reference(this, "sumoManagerModule", true);
    auto movements = readSumoTrafficLightMovements(par("roadNetwork").xmlValue(),
        [this](const char *id) { return manager->isTrafficLightRequested(id); }, true);
    layer = new osg::Group();
    layer->setName("sumoTrafficLights");
    layer->getOrCreateStateSet()->setMode(GL_LIGHTING, osg::StateAttribute::OFF);
    for (auto& movement : movements) {
        signals.emplace_back(std::move(movement));
        auto& signal = signals.back();
        if (signal.displayHead)
            addHead(signal);
        else
            addArrow(signal);
    }
    osg::TopLevelScene::getSimulationScene(visualizationTargetModule)->addChild(layer);
}

void SumoTrafficLightOsgVisualizer::refreshDisplay() const
{
    VisualizerBase::refreshDisplay();
    if (!manager)
        return;
    const auto& states = manager->getSnapshot().trafficLights;
    for (const auto& signal : signals) {
        auto controller = states.find(signal.controller);
        char state = signal.getState(controller == states.end() ? nullptr : &controller->second.state);
        auto aspect = getSumoSignalAspect(state);
        if (signal.label) {
            bool walk = aspect == SumoSignalAspect::GO;
            signal.label->setText(aspect == SumoSignalAspect::INACTIVE ? "-" : walk ? "WALK" : "WAIT");
            signal.indicators.front()->setColor(aspect == SumoSignalAspect::INACTIVE ? INACTIVE_COLOR :
                walk ? osg::Vec4(0.08, 0.42, 0.25, 1) : osg::Vec4(0.59, 0.16, 0.17, 1));
        }
        else {
            auto color = getSignalColor(state);
            for (size_t i = 0; i < signal.indicators.size(); ++i)
                signal.indicators[i]->setColor(!signal.displayHead || int(i) == static_cast<int>(aspect) ? color : INACTIVE_COLOR);
        }
    }
}

SumoTrafficLightOsgVisualizer::~SumoTrafficLightOsgVisualizer()
{
    if (layer && layer->getNumParents() != 0)
        layer->getParent(0)->removeChild(layer);
}

} // namespace visualizer
} // namespace inet
