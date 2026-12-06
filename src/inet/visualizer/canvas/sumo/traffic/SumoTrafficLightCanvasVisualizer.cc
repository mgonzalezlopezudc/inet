//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/traffic/SumoTrafficLightCanvasVisualizer.h"

#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {
namespace visualizer {

Define_Module(SumoTrafficLightCanvasVisualizer);

static cFigure::Color getSignalColor(char state)
{
    switch (getSumoSignalAspect(state)) {
        case SumoSignalAspect::STOP:
            return cFigure::Color("red");
        case SumoSignalAspect::CAUTION:
            return cFigure::Color("orange");
        case SumoSignalAspect::GO:
            return cFigure::Color(state == 'g' ? "yellowgreen" : "green");
        default:
            return cFigure::Color("gray");
    }
}

void SumoTrafficLightCanvasVisualizer::addSignalHead(cGroupFigure& layer, Movement& movement,
        const cFigure::Point& position, const char *name)
{
    auto panel = new cPanelFigure(name);
    panel->setPosition(position);
    panel->setTooltip(name);
    panel->setTags(tags);
    layer.addFigure(panel);

    auto housing = new cRectangleFigure("housing");
    housing->setBounds(movement.isPedestrian ? cFigure::Rectangle(-15, -6.5, 30, 13) :
        cFigure::Rectangle(-5, -11, 10, 22));
    housing->setCornerRadius(3);
    housing->setFilled(true);
    housing->setFillColor(cFigure::Color(30, 44, 49));
    housing->setLineColor(cFigure::Color(225, 238, 233));
    panel->addFigure(housing);
    if (movement.isPedestrian) {
        movement.pedestrianFace = housing;
        auto label = new cTextFigure("indication");
        label->setAnchor(cFigure::ANCHOR_CENTER);
        label->setFont(cFigure::Font("", 8, cFigure::FONT_BOLD));
        label->setColor(cFigure::WHITE);
        panel->addFigure(label);
        movement.pedestrianLabel = label;
    }
    else {
        for (size_t i = 0; i < movement.lamps.size(); ++i) {
            auto lamp = new cOvalFigure("lamp");
            lamp->setBounds(cFigure::Rectangle(-2.75, -9.0 + 6.25 * i, 5.5, 5.5));
            lamp->setOutlined(false);
            lamp->setFilled(true);
            panel->addFigure(lamp);
            movement.lamps[i] = lamp;
        }
    }
}

void SumoTrafficLightCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displaySignals").boolValue())
        return;

    manager.reference(this, "sumoManagerModule", true);
    auto connections = readSumoTrafficLightMovements(par("roadNetwork").xmlValue(),
        [this](const char *id) { return manager->isTrafficLightRequested(id); }, par("displaySignalHeads").boolValue());
    auto canvas = visualizationTargetModule->getCanvas();
    auto projection = CanvasProjection::getCanvasProjection(canvas);
    auto layer = new cGroupFigure("sumoTrafficLights");
    layer->setZIndex(par("zIndex"));
    canvas->addFigure(layer);
    for (auto& connection : connections) {
        Movement movement(std::move(connection));
        auto name = movement.incomingLane + " to " + movement.outgoingLane;
        if (movement.displayHead) {
            auto signalName = movement.isPedestrian ? name : "Signal for " + movement.incomingLane;
            addSignalHead(*layer, movement, projection->computeCanvasPoint(movement.headPosition), signalName.c_str());
        }
        else {
            auto arrow = new cLineFigure(name.c_str());
            arrow->setTooltip(name.c_str());
            arrow->setStart(projection->computeCanvasPoint(movement.start));
            arrow->setEnd(projection->computeCanvasPoint(movement.end));
            arrow->setLineColor(getSignalColor('\0'));
            arrow->setLineWidth(2);
            arrow->setEndArrowhead(cFigure::ARROW_SIMPLE);
            arrow->setTags(tags);
            layer->addFigure(arrow);
            movement.arrow = arrow;
        }
        movements.push_back(std::move(movement));
    }
}

void SumoTrafficLightCanvasVisualizer::refreshDisplay() const
{
    VisualizerBase::refreshDisplay();
    if (!manager)
        return;

    const auto& states = manager->getSnapshot().trafficLights;
    for (const auto& movement : movements) {
        char state = movement.getState(states);
        if (movement.arrow != nullptr)
            movement.arrow->setLineColor(getSignalColor(state));
        else if (movement.isPedestrian) {
            auto aspect = getSumoSignalAspect(state);
            auto color = aspect == SumoSignalAspect::INACTIVE ? cFigure::Color(83, 91, 94) :
                aspect == SumoSignalAspect::GO ? cFigure::Color(20, 107, 64) : cFigure::Color(151, 42, 43);
            movement.pedestrianFace->setFillColor(color);
            movement.pedestrianLabel->setText(aspect == SumoSignalAspect::INACTIVE ? "-" :
                aspect == SumoSignalAspect::GO ? "WALK" : "WAIT");
        }
        else {
            int activeLamp = static_cast<int>(getSumoSignalAspect(state));
            auto litColor = state == 'G' ? cFigure::Color(68, 221, 115) : getSignalColor(state);
            for (size_t i = 0; i < movement.lamps.size(); ++i)
                movement.lamps[i]->setFillColor(int(i) == activeLamp ? litColor : cFigure::Color(66, 82, 88));
        }
    }
}

} // namespace visualizer
} // namespace inet
