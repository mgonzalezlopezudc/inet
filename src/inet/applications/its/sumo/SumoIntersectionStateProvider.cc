//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <charconv>

#include "inet/applications/its/MapemService.h"
#include "inet/applications/its/SpatemService.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/geometry/common/GeographicCoordinateSystem.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

namespace {

const char *getRequiredAttribute(const cXMLElement& element, const char *name)
{
    const auto value = element.getAttribute(name);
    if (!value || !*value)
        throw cRuntimeError("Intersection element %s requires %s", element.getTagName(), name);
    return value;
}

int getIntAttribute(const cXMLElement& element, const char *name, int min, int max)
{
    const auto start = getRequiredAttribute(element, name);
    const auto end = start + strlen(start);
    int value = 0;
    const auto result = std::from_chars(start, end, value);
    if (result.ec != std::errc{} || result.ptr != end || value < min || value > max)
        throw cRuntimeError("Invalid %s in intersection element %s", name, element.getTagName());
    return value;
}

its::MovementPhase movementPhase(char state)
{
    switch (state) {
        case 'r': return its::MovementPhase::StopAndRemain;
        case 'G': return its::MovementPhase::ProtectedMovementAllowed;
        case 'y': return its::MovementPhase::ProtectedClearance;
        default: throw cRuntimeError("Unsupported phase '%c' in fixed-time intersection", state);
    }
}

} // namespace

class SumoIntersectionStateProvider : public SimpleModule, public cListener
{
  private:
    opp_component_ptr<SumoScenarioManager> manager;
    MapemService *mapem = nullptr;
    SpatemService *spatem = nullptr;
    its::Mapem topology;
    std::string lightId;
    std::map<uint8_t, unsigned int> linkIndices;
    int64_t utcOriginMilliseconds = 0;
    bool publishedMap = false;

    void readTopology(const cXMLElement& xml, const IGeographicCoordinateSystem& coordinates)
    {
        lightId = getRequiredAttribute(xml, "light");
        topology.intersection.id = getIntAttribute(xml, "id", 0, UINT16_MAX);
        if (xml.getAttribute("region"))
            topology.intersection.region = getIntAttribute(xml, "region", 0, UINT16_MAX);
        topology.geometryRevision = topology.issueRevision = getIntAttribute(xml, "revision", 0, 127);
        const auto x = getIntAttribute(xml, "x", INT_MIN, INT_MAX);
        const auto y = getIntAttribute(xml, "y", INT_MIN, INT_MAX);
        const auto center = coordinates.computeGeographicCoordinate(Coord(x, y, 0));
        topology.latitude = std::lround(1e7 * center.latitude.get<deg>());
        topology.longitude = std::lround(1e7 * center.longitude.get<deg>());
        for (const auto laneElement : xml.getChildrenByTagName("lane")) {
            its::IntersectionLane lane;
            lane.id = getIntAttribute(*laneElement, "id", 1, 254);
            const std::string direction = getRequiredAttribute(*laneElement, "direction");
            if (direction != "ingress" && direction != "egress")
                throw cRuntimeError("Unknown intersection lane direction: %s", direction.c_str());
            lane.ingress = direction == "ingress";
            for (const auto node : laneElement->getChildrenByTagName("node"))
                lane.nodes.push_back({static_cast<int16_t>(getIntAttribute(*node, "east", -4095, 4095)),
                    static_cast<int16_t>(getIntAttribute(*node, "north", -4095, 4095))});
            for (const auto connection : laneElement->getChildrenByTagName("connection")) {
                const auto egress = getIntAttribute(*connection, "egress", 1, 254);
                const auto group = getIntAttribute(*connection, "group", 1, 255);
                const auto index = getIntAttribute(*connection, "linkIndex", 0, INT_MAX);
                const auto [it, inserted] = linkIndices.emplace(group, index);
                if (!inserted && it->second != static_cast<unsigned int>(index))
                    throw cRuntimeError("Intersection signal group %d has conflicting SUMO link indices", group);
                lane.connections.push_back({static_cast<uint8_t>(egress), static_cast<uint8_t>(group)});
            }
            topology.lanes.push_back(std::move(lane));
        }
        if (linkIndices.empty())
            throw cRuntimeError("Intersection needs at least one signal group");
    }

    void initialize() override
    {
        SimpleModule::initialize();
        manager = getModuleFromPar<SumoScenarioManager>(par("managerModule"), this);
        mapem = getModuleFromPar<MapemService>(par("mapemModule"), this);
        spatem = getModuleFromPar<SpatemService>(par("spatemModule"), this);
        const auto coordinates = getModuleFromPar<IGeographicCoordinateSystem>(par("coordinateSystemModule"), this);
        utcOriginMilliseconds = par("utcOriginMilliseconds").intValue();
        its::Spatem().setPublicationTime(utcOriginMilliseconds);
        readTopology(*par("intersection").xmlValue(), *coordinates);
        manager->subscribe(SumoScenarioManager::stepCompletedSignal, this);
    }

    void receiveSignal(cComponent *, simsignal_t, const SimTime& time, cObject *) override
    {
        Enter_Method_Silent();
        const auto& snapshot = manager->getSnapshot();
        const auto light = snapshot.trafficLights.find(lightId);
        if (light == snapshot.trafficLights.end())
            throw cRuntimeError("SUMO snapshot lacks configured traffic light '%s'", lightId.c_str());
        its::Spatem phases;
        phases.intersection = topology.intersection;
        phases.geometryRevision = topology.geometryRevision;
        phases.status = 0x0400; // IntersectionStatusObject.fixedTimeOperation.
        phases.setPublicationTime(utcOriginMilliseconds + time.inUnit(SIMTIME_MS));
        const auto timing = snapshot.trafficLightTiming.find(lightId);
        const auto nextSwitch = timing == snapshot.trafficLightTiming.end() ? std::nullopt : timing->second.nextSwitch;
        const auto endMark = nextSwitch && *nextSwitch >= time ? std::optional<uint16_t>(phases.getEndTimeMark(
            utcOriginMilliseconds + nextSwitch->inUnit(SIMTIME_MS))) : std::nullopt;
        for (const auto& [group, index] : linkIndices) {
            if (index >= light->second.size())
                throw cRuntimeError("SUMO traffic light '%s' has no link index %u", lightId.c_str(), index);
            phases.movements.push_back({group, movementPhase(light->second[index]), endMark});
        }
        if (!publishedMap) {
            if (!mapem->publish(topology))
                throw cRuntimeError("The configured intersection topology cannot be published");
            publishedMap = true;
        }
        if (!spatem->publish(std::move(phases)))
            throw cRuntimeError("The sampled intersection state cannot be published");
    }

  public:
    ~SumoIntersectionStateProvider() override
    {
        if (manager)
            manager->unsubscribe(SumoScenarioManager::stepCompletedSignal, this);
    }
};

Define_Module(SumoIntersectionStateProvider);

} // namespace inet
