//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/traffic/SumoTrafficLightCanvasVisualizer.h"

#include <charconv>
#include <cstring>

#include "inet/common/XMLUtils.h"
#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"
#include "inet/visualizer/canvas/sumo/SumoRoadGeometry.h"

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
    auto geometry = SumoRoadGeometry::parse(network, SumoRoadGeometry::EdgeSelection::ALL);
    std::map<std::string, const SumoRoadGeometry::Shape *> lanes;
    for (const auto& lane : geometry.lanes)
        lanes.emplace(lane.id, &lane);

    auto canvas = visualizationTargetModule->getCanvas();
    auto projection = CanvasProjection::getCanvasProjection(canvas);
    auto layer = new cGroupFigure("sumoTrafficLights");
    layer->setZIndex(par("zIndex"));
    canvas->addFigure(layer);
    for (auto connection : network->getChildrenByTagName("connection")) {
        const char *controller = connection->getAttribute("tl");
        if (controller == nullptr || !manager->isTrafficLightRequested(controller))
            continue;
        std::string incoming = std::string(xmlutils::getMandatoryFilledAttribute(*connection, "from")) +
            "_" + xmlutils::getMandatoryFilledAttribute(*connection, "fromLane");
        std::string outgoing = std::string(xmlutils::getMandatoryFilledAttribute(*connection, "to")) +
            "_" + xmlutils::getMandatoryFilledAttribute(*connection, "toLane");
        auto incomingLane = lanes.find(incoming);
        auto outgoingLane = lanes.find(outgoing);
        if (incomingLane == lanes.end() || outgoingLane == lanes.end())
            throw cRuntimeError("SUMO traffic light '%s' has an unknown lane in movement '%s' to '%s'",
                controller, incoming.c_str(), outgoing.c_str());
        const char *indexText = xmlutils::getMandatoryFilledAttribute(*connection, "linkIndex");
        const char *indexEnd = indexText + strlen(indexText);
        int index;
        auto [end, error] = std::from_chars(indexText, indexEnd, index);
        if (error != std::errc{} || end != indexEnd)
            throw cRuntimeError("SUMO traffic light '%s' has invalid linkIndex '%s' for movement '%s' to '%s'",
                controller, indexText, incoming.c_str(), outgoing.c_str());
        auto name = incoming + " to " + outgoing;
        auto figure = new cLineFigure(name.c_str());
        figure->setTooltip(name.c_str());
        figure->setStart(projection->computeCanvasPoint(incomingLane->second->points.back()));
        figure->setEnd(projection->computeCanvasPoint(outgoingLane->second->points.front()));
        figure->setLineColor(getSignalColor('\0'));
        figure->setLineWidth(2);
        figure->setEndArrowhead(cFigure::ARROW_SIMPLE);
        figure->setTags(tags);
        layer->addFigure(figure);
        movements.push_back({controller, std::move(incoming), std::move(outgoing), index, figure});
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
        char state = '\0';
        if (controller != states.end()) {
            int index = movement.signalIndex;
            if (index < 0 || size_t(index) >= controller->second.size())
                throw cRuntimeError("SUMO traffic light '%s' linkIndex %d is out of range for movement '%s' to '%s'",
                    movement.controller.c_str(), index, movement.incomingLane.c_str(), movement.outgoingLane.c_str());
            state = controller->second[index];
        }
        movement.figure->setLineColor(getSignalColor(state));
    }
}

} // namespace visualizer
} // namespace inet
