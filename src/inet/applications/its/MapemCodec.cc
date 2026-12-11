//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <array>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/applications/its/ItsFacilitiesConstraints.h"
#include "inet/applications/its/ItsInfrastructureMessages.h"

namespace inet::its {

using namespace constraints;

namespace {

constexpr UperRange laneCount{1, 255};
constexpr UperRange nodeCount{2, 63};
constexpr UperRange connectionCount{1, 16};
constexpr UperRange nodeOffset{-4096, 4095};

void validateLanes(const std::vector<IntersectionLane>& lanes)
{
    std::array<const IntersectionLane *, 256> byId{};
    for (const auto& lane : lanes) {
        if (lane.id == 0 || lane.id == 255 || byId[lane.id] || (!lane.ingress && !lane.connections.empty()))
            throw cRuntimeError("Invalid MAPEM vehicle lane");
        byId[lane.id] = &lane;
        for (const auto& node : lane.nodes)
            if (node.east == nodeOffset.minimum || node.north == nodeOffset.minimum)
                throw cRuntimeError("MAPEM lane node offset unavailable");
    }
    for (const auto& lane : lanes)
        for (const auto& connection : lane.connections)
            if (!byId[connection.egressLane] || byId[connection.egressLane]->ingress || connection.signalGroup == 0)
                throw cRuntimeError("MAPEM connection must have an egress lane and a signal group");
}

void encodeLane(UperWriter& writer, const IntersectionLane& lane)
{
    writer.bits(lane.connections.empty() ? 0 : 4, 8); // GenericLane extension and seven root optionals.
    writer.bits(lane.id, 8);
    writer.flag(false); // LaneAttributes regional extension absent.
    writer.bits(lane.ingress ? 2 : 1, 2);
    writer.bits(0, 10); // LaneSharing.
    writer.bits(0, 4); // Root LaneTypeAttributes.vehicle alternative.
    writer.bits(0, 9); // Root LaneAttributes-Vehicle bit string, no flags set.
    writer.bits(0, 2); // Root NodeListXY.nodes alternative.
    writer.integer(lane.nodes.size(), nodeCount);
    for (const auto& node : lane.nodes) {
        writer.bits(0, 2); // NodeXY extension and optional attributes.
        writer.bits(3, 3); // node-XY4.
        writer.integer(node.east, nodeOffset);
        writer.integer(node.north, nodeOffset);
    }
    if (!lane.connections.empty()) {
        writer.integer(lane.connections.size(), connectionCount);
        for (const auto& connection : lane.connections) {
            writer.bits(8, 5); // Connection optionals followed by the ConnectingLane maneuver flag.
            writer.bits(connection.egressLane, 8);
            writer.bits(connection.signalGroup, 8);
        }
    }
}

IntersectionLane decodeLane(UperReader& reader)
{
    const auto flags = reader.bits(8);
    if (flags != 0 && flags != 4)
        throw cRuntimeError("Unsupported MAPEM lane fields");
    IntersectionLane lane;
    lane.id = reader.bits(8);
    reader.expect(0, 1);
    const auto direction = reader.bits(2);
    if (direction != 1 && direction != 2)
        throw cRuntimeError("Unsupported MAPEM lane direction");
    lane.ingress = direction == 2;
    reader.expect(0, 10 + 4 + 9 + 2);
    const auto numNodes = reader.integer(nodeCount);
    for (auto i = 0; i < numNodes; ++i) {
        reader.expect(3, 5);
        const auto east = reader.integer(nodeOffset);
        const auto north = reader.integer(nodeOffset);
        lane.nodes.push_back({static_cast<int16_t>(east), static_cast<int16_t>(north)});
    }
    if (flags != 0) {
        const auto numConnections = reader.integer(connectionCount);
        for (auto i = 0; i < numConnections; ++i) {
            reader.expect(8, 5);
            const auto egress = reader.bits(8);
            const auto group = reader.bits(8);
            lane.connections.push_back({static_cast<uint8_t>(egress), static_cast<uint8_t>(group)});
        }
    }
    return lane;
}

} // namespace

void IntersectionReference::encode(UperWriter& writer) const
{
    writer.flag(region.has_value());
    if (region)
        writer.bits(*region, 16);
    writer.bits(id, 16);
}

IntersectionReference IntersectionReference::decode(UperReader& reader)
{
    IntersectionReference result;
    if (reader.flag())
        result.region = reader.bits(16);
    result.id = reader.bits(16);
    return result;
}

std::vector<uint8_t> Mapem::encode() const
{
    validateLanes(lanes);
    UperWriter writer;
    encodePduHeader(writer, 5, stationId);
    writer.bits(16, 9); // Root MapData with intersections present.
    writer.integer(issueRevision, {0, 127});
    writer.bits(0, 5 + 6); // One IntersectionGeometry with no optional fields.
    intersection.encode(writer);
    writer.integer(geometryRevision, {0, 127});
    writer.bits(0, 3); // Position3D extension, elevation and regional fields absent.
    writer.integer(latitude, Latitude);
    writer.integer(longitude, Longitude);
    writer.integer(lanes.size(), laneCount);
    for (const auto& lane : lanes)
        encodeLane(writer, lane);
    return writer.bytes();
}

Mapem Mapem::decode(const std::vector<uint8_t>& bytes)
{
    UperReader reader(bytes);
    Mapem result;
    result.stationId = decodePduHeader(reader, 5);
    reader.expect(16, 9);
    result.issueRevision = reader.integer({0, 127});
    reader.expect(0, 5 + 6);
    result.intersection = IntersectionReference::decode(reader);
    result.geometryRevision = reader.integer({0, 127});
    reader.expect(0, 3);
    result.latitude = reader.integer(Latitude);
    result.longitude = reader.integer(Longitude);
    const auto numLanes = reader.integer(laneCount);
    for (auto i = 0; i < numLanes; ++i)
        result.lanes.push_back(decodeLane(reader));
    reader.finish();
    validateLanes(result.lanes);
    return result;
}

} // namespace inet::its
