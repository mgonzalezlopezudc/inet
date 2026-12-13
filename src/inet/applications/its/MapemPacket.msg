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

//
// 2D Cartesian node offset relative to the intersection reference point.
//
// @see ~IntersectionLane, ~MapemPacket
//
struct LaneNodeOffset
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    int16_t east; // Eastward offset from the intersection reference point in centimeters (-4095..4095).
    int16_t north; // Northward offset from the intersection reference point in centimeters (-4095..4095).
}

//
// Permitted movement from an ingress lane to an egress lane and its signal group.
//
// @see ~IntersectionLane, ~SignalMovement, ~MapemPacket
//
struct LaneConnection
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint8_t egressLane; // Target egress lane identifier (1..254).
    uint8_t signalGroup; // Controlling SAE J2735 / ETSI `SignalGroupID` (1..255).
}

//
// Vehicle lane geometry and outgoing connections within a MAPEM topology.
//
// @see ~LaneNodeOffset, ~LaneConnection, ~MapemPacket
//
class IntersectionLane
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint8_t id; // Lane identifier within the intersection (1..254).
    bool ingress; // True for ingress approach lanes, false for egress departure lanes.
    LaneNodeOffset nodes[] @custom @nopack; // Centerline geometry ~LaneNodeOffset points along the lane.
    LaneConnection connections[] @custom @nopack; // Permitted lane-to-lane ~LaneConnection entries (ingress lanes only).
}

//
// ETSI TS 103 301 Map Data Extended Message (MAPEM) PDU chunk.
//
// Wraps a UPER-serializable `inet::its::Mapem` intersection topology for
// ~MapemService over BTP-B (port 2003) and exposes read-only descriptor fields
// reflecting the encoded MAPEM values.
//
// @see ~MapemService, ~SpatemPacket, ~IntersectionReference, ~IntersectionLane
//
class MapemPacket extends FieldsChunk
{
    @descriptor(readonly);
    @packetData;
    uint32_t stationId @custom @nopack; // Originating 32-bit RSU ITS station identifier.
    uint8_t issueRevision @custom @nopack; // MAPEM message issue revision counter.
    IntersectionReference intersection @custom @nopack; // Globally unique ~IntersectionReference identifier.
    uint16_t intersectionId @custom @nopack; // Shorthand 16-bit local intersection ID from `intersection`.
    uint8_t geometryRevision @custom @nopack; // Intersection geometry revision counter (0..127) matched against ~SpatemPacket.
    int32_t latitude @custom @nopack; // Intersection reference point WGS-84 latitude in 1e-7 degrees.
    int32_t longitude @custom @nopack; // Intersection reference point WGS-84 longitude in 1e-7 degrees.
    IntersectionLane lanes[] @custom @nopack; // Configured ingress and egress ~IntersectionLane definitions.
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
