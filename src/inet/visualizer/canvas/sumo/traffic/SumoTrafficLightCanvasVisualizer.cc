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
    switch (state) {
        case 'r':
        case 'R':
            return cFigure::Color("red");
        case 'y':
        case 'Y':
            return cFigure::Color("orange");
        case 'g':
            return cFigure::Color("yellowgreen");
        case 'G':
            return cFigure::Color("green");
        default:
            return cFigure::Color("gray");
    }
}

void SumoTrafficLightCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displaySignals").boolValue())
        return;

    manager.reference(this, "sumoManagerModule", true);
    auto network = par("roadNetwork").xmlValue();
    auto lightMovements = readSumoTrafficLightMovements(network, [](const char *) { return true; }, false);

    auto canvas = visualizationTargetModule->getCanvas();
    auto projection = CanvasProjection::getCanvasProjection(canvas);
    auto layer = new cGroupFigure("sumoTrafficLights");
    layer->setZIndex(par("zIndex"));
    canvas->addFigure(layer);
    for (auto& movement : lightMovements) {
        auto name = movement.incomingLane + " to " + movement.outgoingLane;
        auto figure = new cLineFigure(name.c_str());
        figure->setTooltip(name.c_str());
        figure->setStart(projection->computeCanvasPoint(movement.start));
        figure->setEnd(projection->computeCanvasPoint(movement.end));
        figure->setLineColor(getSignalColor('\0'));
        figure->setLineWidth(2);
        figure->setEndArrowhead(cFigure::ARROW_SIMPLE);
        figure->setTags(tags);
        layer->addFigure(figure);
        movements.push_back({std::move(movement), figure});
    }
}

void SumoTrafficLightCanvasVisualizer::refreshDisplay() const
{
    VisualizerBase::refreshDisplay();
    if (!manager)
        return;

    const auto& states = manager->getSnapshot().trafficLights;
    for (const auto& movement : movements) {
        auto controller = states.find(movement.controller);
        char state = movement.getState(controller == states.end() ? nullptr : &controller->second.state);
        movement.figure->setLineColor(getSignalColor(state));
    }
}

} // namespace visualizer
} // namespace inet
