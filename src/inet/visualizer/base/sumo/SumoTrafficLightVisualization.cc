//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/visualizer/base/sumo/SumoTrafficLightVisualization.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <map>
#include <set>

#include "inet/common/XMLUtils.h"
#include "inet/visualizer/base/sumo/SumoRoadGeometry.h"

namespace inet {
namespace visualizer {

SumoSignalAspect getSumoSignalAspect(char state)
{
    switch (state) {
        case 'r':
        case 'R':
            return SumoSignalAspect::STOP;
        case 'y':
        case 'Y':
            return SumoSignalAspect::CAUTION;
        case 'g':
        case 'G':
            return SumoSignalAspect::GO;
        default:
            return SumoSignalAspect::INACTIVE;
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

std::vector<SumoTrafficLightMovement> readSumoTrafficLightMovements(const cXMLElement *network,
        const std::function<bool(const char *)>& isRequested, bool compactHeads)
{
    auto selection = compactHeads ? SumoRoadGeometry::EdgeSelection::ALL : SumoRoadGeometry::EdgeSelection::NORMAL;
    auto geometry = SumoRoadGeometry::parse(network, selection);
    std::map<std::string, const SumoRoadGeometry::Lane *> lanes;
    for (const auto& lane : geometry.lanes)
        lanes.emplace(lane.id, &lane);

    std::vector<SumoTrafficLightMovement> movements;
    for (auto connection : network->getChildrenByTagName("connection")) {
        const char *controller = connection->getAttribute("tl");
        if (controller == nullptr || *controller == '\0' || !isRequested(controller))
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
        const auto& from = lanes.at(incoming)->points;
        const auto& to = outgoingLane->second->points;
        Coord headPosition = isPedestrian ? getPedestrianSignalPosition(from, to) : getVehicleSignalPosition(from);
        Coord direction = to.back() - to.front();
        if (!isPedestrian)
            for (auto it = from.rbegin() + 1; it != from.rend(); ++it) {
                auto segment = from.back() - *it;
                if (segment != Coord::ZERO) {
                    direction = segment;
                    break;
                }
            }
        movements.push_back({controller, std::move(incoming), std::move(outgoing), index, isPedestrian,
            false, from.back(), to.front(), headPosition, direction});
    }
    if (!compactHeads)
        return movements;

    using Approach = std::pair<std::string, std::string>;
    auto getApproach = [](const SumoTrafficLightMovement& movement) {
        return Approach(movement.incomingLane, movement.isPedestrian ? movement.outgoingLane : "");
    };
    std::map<Approach, std::set<std::pair<std::string, int>>> signalsByApproach;
    for (const auto& movement : movements)
        signalsByApproach[getApproach(movement)].emplace(movement.controller, movement.signalIndex);

    std::vector<SumoTrafficLightMovement> result;
    std::set<Approach> displayedHeads;
    for (auto& movement : movements) {
        auto approach = getApproach(movement);
        movement.displayHead = signalsByApproach.at(approach).size() == 1;
        if (!movement.displayHead || displayedHeads.insert(approach).second)
            result.push_back(std::move(movement));
    }
    return result;
}

char SumoTrafficLightMovement::getState(const std::string *state) const
{
    if (state == nullptr)
        return '\0';
    if (signalIndex < 0 || size_t(signalIndex) >= state->size())
        throw cRuntimeError("SUMO traffic light '%s' linkIndex %d is out of range for movement '%s' to '%s'",
            controller.c_str(), signalIndex, incomingLane.c_str(), outgoingLane.c_str());
    return (*state)[signalIndex];
}

} // namespace visualizer
} // namespace inet
