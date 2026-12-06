//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.applications.its.IntersectionReference;
import inet.common.packet.chunk.Chunk;

cplusplus {{
namespace inet::its {
void doParsimPacking(omnetpp::cCommBuffer *buffer, const Mapem& map);
void doParsimUnpacking(omnetpp::cCommBuffer *buffer, Mapem& map);
}
}}

namespace inet::its;

struct LaneNodeOffset
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    int16_t east;
    int16_t north;
}

struct LaneConnection
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint8_t egressLane;
    uint8_t signalGroup;
}

class IntersectionLane
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint8_t id;
    bool ingress;
    LaneNodeOffset nodes[] @custom @nopack;
    LaneConnection connections[] @custom @nopack;
}

class MapemPacket extends FieldsChunk
{
    @descriptor(readonly);
    @packetData;
    uint32_t stationId @custom @nopack;
    uint8_t issueRevision @custom @nopack;
    IntersectionReference intersection @custom @nopack;
    uint16_t intersectionId @custom @nopack;
    uint8_t geometryRevision @custom @nopack;
    int32_t latitude @custom @nopack;
    int32_t longitude @custom @nopack;
    IntersectionLane lanes[] @custom @nopack;
}

cplusplus(MapemPacket) {{
  private:
    Mapem mapem;

  public:
    const Mapem& getMapem() const { return mapem; }
    void setMapem(Mapem value) { handleChange(); mapem = std::move(value); }
    uint32_t getStationId() const { return mapem.stationId; }
    uint8_t getIssueRevision() const { return mapem.issueRevision; }
    const IntersectionReference& getIntersection() const { return mapem.intersection; }
    uint16_t getIntersectionId() const { return mapem.intersection.id; }
    uint8_t getGeometryRevision() const { return mapem.geometryRevision; }
    int32_t getLatitude() const { return mapem.latitude; }
    int32_t getLongitude() const { return mapem.longitude; }
    size_t getLanesArraySize() const { return mapem.lanes.size(); }
    const IntersectionLane& getLanes(size_t index) const { return mapem.lanes.at(index); }
}}

cplusplus(MapemPacket::copy) {{
    mapem = other.mapem;
}}

cplusplus(MapemPacket::parsimPack) {{
    doParsimPacking(b, mapem);
}}

cplusplus(MapemPacket::parsimUnpack) {{
    doParsimUnpacking(b, mapem);
}}
