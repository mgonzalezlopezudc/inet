//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/canvas/sumo/traffic/SumoTrafficLightCanvasVisualizer.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <set>

#include "inet/common/XMLUtils.h"
#include "inet/common/geometry/common/CanvasProjection.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"
#include "inet/visualizer/canvas/sumo/SumoRoadGeometry.h"

namespace inet {
namespace visualizer {

Define_Module(SumoTrafficLightCanvasVisualizer);

enum class SignalAspect { INACTIVE = -1, STOP, CAUTION, GO };

static SignalAspect getSignalAspect(char state)
{
    switch (state) {
        case 'r':
        case 'R':
            return SignalAspect::STOP;
        case 'y':
        case 'Y':
            return SignalAspect::CAUTION;
        case 'g':
        case 'G':
            return SignalAspect::GO;
        default:
            return SignalAspect::INACTIVE;
    }
}

static cFigure::Color getSignalColor(char state)
{
    switch (getSignalAspect(state)) {
        case SignalAspect::STOP:
            return cFigure::Color("red");
        case SignalAspect::CAUTION:
            return cFigure::Color("orange");
        case SignalAspect::GO:
            return cFigure::Color(state == 'g' ? "yellowgreen" : "green");
        default:
            return cFigure::Color("gray");
    }
}

static int parseSignalIndex(const cXMLElement& connection, const char *controller,
        const std::string& incoming, const std::string& outgoing)
{
    const char *indexText = xmlutils::getMandatoryFilledAttribute(connection, "linkIndex");
    const char *indexEnd = indexText + strlen(indexText);
    int index;
    auto [end, error] = std::from_chars(indexText, indexEnd, index);
    if (error != std::errc{} || end != indexEnd)
        throw cRuntimeError("SUMO traffic light '%s' has invalid linkIndex '%s' for movement '%s' to '%s'",
            controller, indexText, incoming.c_str(), outgoing.c_str());
    return index;
}

static Coord getVehicleSignalPosition(const std::vector<Coord>& points)
{
    const auto& end = points.back();
    for (auto it = points.rbegin() + 1; it != points.rend(); ++it) {
        auto direction = end - *it;
        if (direction != Coord::ZERO) {
            double distance = direction.length();
            direction /= distance;
            auto right = Coord(direction.y, -direction.x, 0);
            return end - direction * std::min(distance, 7.0) + right * 2.6;
        }
    }
    return end;
}

static Coord getPedestrianSignalPosition(const std::vector<Coord>& approach, const std::vector<Coord>& crossing)
{
    Coord center = Coord::ZERO;
    for (const auto& point : approach)
        center += point;
    center /= approach.size();
    // Leave room between neighboring crosswalk indicators at the corner.
    auto setback = crossing.front() - crossing.back();
    double distance = setback.length();
    return distance == 0 ? center : center + setback * (1.5 / distance);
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

std::vector<SumoTrafficLightCanvasVisualizer::Movement> SumoTrafficLightCanvasVisualizer::readMovements(
        const cXMLElement *network, const LaneMap& lanes)
{
    std::vector<Movement> connections;
    for (auto connection : network->getChildrenByTagName("connection")) {
        const char *controller = connection->getAttribute("tl");
        if (controller == nullptr || !manager->isTrafficLightRequested(controller))
            continue;
        std::string incoming = std::string(xmlutils::getMandatoryFilledAttribute(*connection, "from")) +
            "_" + xmlutils::getMandatoryFilledAttribute(*connection, "fromLane");
        std::string outgoing = std::string(xmlutils::getMandatoryFilledAttribute(*connection, "to")) +
            "_" + xmlutils::getMandatoryFilledAttribute(*connection, "toLane");
        auto outgoingLane = lanes.find(outgoing);
        if (lanes.count(incoming) == 0 || outgoingLane == lanes.end())
            throw cRuntimeError("SUMO traffic light '%s' has an unknown lane in movement '%s' to '%s'",
                controller, incoming.c_str(), outgoing.c_str());
        int index = parseSignalIndex(*connection, controller, incoming, outgoing);
        bool isPedestrian = outgoingLane->second->kind == SumoRoadGeometry::LaneKind::CROSSING;
        connections.push_back({controller, std::move(incoming), std::move(outgoing), index, isPedestrian});
    }
    return connections;
}

void SumoTrafficLightCanvasVisualizer::initialize(int stage)
{
    VisualizerBase::initialize(stage);
    if (!hasGUI() || stage != INITSTAGE_LAST || !par("displaySignals").boolValue())
        return;

    manager.reference(this, "sumoManagerModule", true);
    auto network = par("roadNetwork").xmlValue();
    auto geometry = SumoRoadGeometry::parse(network, SumoRoadGeometry::EdgeSelection::ALL);
    LaneMap lanes;
    for (const auto& lane : geometry.lanes)
        lanes.emplace(lane.id, &lane);
    auto connections = readMovements(network, lanes);

    bool displaySignalHeads = par("displaySignalHeads");
    using Approach = std::pair<std::string, std::string>;
    auto getApproach = [](const Movement& movement) {
        return Approach(movement.incomingLane, movement.isPedestrian ? movement.outgoingLane : "");
    };
    std::map<Approach, std::set<std::pair<std::string, int>>> signalsByApproach;
    if (displaySignalHeads)
        for (const auto& movement : connections)
            signalsByApproach[getApproach(movement)].emplace(movement.controller, movement.signalIndex);

    auto canvas = visualizationTargetModule->getCanvas();
    auto projection = CanvasProjection::getCanvasProjection(canvas);
    auto layer = new cGroupFigure("sumoTrafficLights");
    layer->setZIndex(par("zIndex"));
    canvas->addFigure(layer);
    std::set<Approach> displayedHeads;
    for (auto& movement : connections) {
        auto name = movement.incomingLane + " to " + movement.outgoingLane;
        const auto& incoming = *lanes.at(movement.incomingLane);
        auto approach = getApproach(movement);
        // Distinct signal indices on one approach need per-movement arrows.
        if (displaySignalHeads && signalsByApproach.at(approach).size() == 1) {
            if (!displayedHeads.insert(approach).second)
                continue;
            auto position = movement.isPedestrian ?
                getPedestrianSignalPosition(incoming.points, lanes.at(movement.outgoingLane)->points) :
                getVehicleSignalPosition(incoming.points);
            auto signalName = movement.isPedestrian ? name : "Signal for " + movement.incomingLane;
            addSignalHead(*layer, movement, projection->computeCanvasPoint(position), signalName.c_str());
        }
        else {
            auto arrow = new cLineFigure(name.c_str());
            arrow->setTooltip(name.c_str());
            arrow->setStart(projection->computeCanvasPoint(incoming.points.back()));
            arrow->setEnd(projection->computeCanvasPoint(lanes.at(movement.outgoingLane)->points.front()));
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
        auto controller = states.find(movement.controller);
        char state = '\0';
        if (controller != states.end()) {
            int index = movement.signalIndex;
            if (index < 0 || size_t(index) >= controller->second.size())
                throw cRuntimeError("SUMO traffic light '%s' linkIndex %d is out of range for movement '%s' to '%s'",
                    movement.controller.c_str(), index, movement.incomingLane.c_str(), movement.outgoingLane.c_str());
            state = controller->second[index];
        }
        if (movement.arrow != nullptr)
            movement.arrow->setLineColor(getSignalColor(state));
        else if (movement.isPedestrian) {
            auto aspect = getSignalAspect(state);
            auto color = aspect == SignalAspect::INACTIVE ? cFigure::Color(83, 91, 94) :
                aspect == SignalAspect::GO ? cFigure::Color(20, 107, 64) : cFigure::Color(151, 42, 43);
            movement.pedestrianFace->setFillColor(color);
            movement.pedestrianLabel->setText(aspect == SignalAspect::INACTIVE ? "-" :
                aspect == SignalAspect::GO ? "WALK" : "WAIT");
        }
        else {
            int activeLamp = static_cast<int>(getSignalAspect(state));
            auto litColor = state == 'G' ? cFigure::Color(68, 221, 115) : getSignalColor(state);
            for (size_t i = 0; i < movement.lamps.size(); ++i)
                movement.lamps[i]->setFillColor(int(i) == activeLamp ? litColor : cFigure::Color(66, 82, 88));
        }
    }
}

} // namespace visualizer
} // namespace inet
