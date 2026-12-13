//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.applications.its.IntersectionReference;
import inet.common.packet.chunk.Chunk;

cplusplus {{
#include "inet/applications/its/SpatemMessage.h"

namespace inet::its {
void doParsimPacking(omnetpp::cCommBuffer *buffer, const Spatem& state);
void doParsimUnpacking(omnetpp::cCommBuffer *buffer, Spatem& state);
}
}}

namespace inet::its;

//
// Current signal phase and optional minimum end-time mark for one SPATEM signal group.
//
// @see ~SpatemPacket, ~LaneConnection
//
class SignalMovement
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint8_t group; // SAE J2735 / ETSI `SignalGroupID` (1..255).
    uint8_t phase @custom @nopack; // ETSI `MovementPhase` state code (0=Unavailable, 1=Dark, 2=StopThenProceed, 3=StopAndRemain, 4=PreMovement, 5=PermissiveMovementAllowed, 6=ProtectedMovementAllowed, 7=PermissiveClearance, 8=ProtectedClearance, 9=CautionConflictingTraffic).
    int minEndTime @custom @nopack; // Optional DSRC `TimeMark` in 0.1 s units within the hour (0..36000), or `-1` if absent.
}

//
// ETSI TS 103 301 Signal Phase and Timing Extended Message (SPATEM) PDU chunk.
//
// Wraps a UPER-serializable `inet::its::Spatem` signal-state snapshot for
// ~SpatemService over BTP-B (port 2004) and exposes read-only descriptor fields
// reflecting the encoded SPATEM values.
//
// @see ~SpatemService, ~MapemPacket, ~IntersectionReference, ~SignalMovement
//
class SpatemPacket extends FieldsChunk
{
    @descriptor(readonly);
    @packetData;
    uint32_t stationId @custom @nopack; // Originating 32-bit RSU ITS station identifier.
    IntersectionReference intersection @custom @nopack; // Globally unique ~IntersectionReference identifier.
    uint8_t geometryRevision @custom @nopack; // Active intersection geometry revision counter (0..127) matching ~MapemPacket.
    uint16_t status @custom @nopack; // 16-bit SAE J2735 `IntersectionStatusObject` bitfield (e.g., `0x0400` for fixed-time operation).
    uint32_t minuteOfYear @custom @nopack; // Publication timestamp minute within the year (0..527039).
    uint16_t millisecondOfMinute @custom @nopack; // Millisecond offset within `minuteOfYear` (0..59999).
    SignalMovement movements[] @custom @nopack; // Current ~SignalMovement states for active signal groups.
    int minEndTime[] @custom @nopack; // Parallel array of DSRC `minEndTime` marks (0.1 s units, or `-1` if absent) matching `movements[]`.
}

cplusplus(SpatemPacket) {{
  private:
    Spatem spatem;

  public:
    const Spatem& getSpatem() const { return spatem; }
    void setSpatem(Spatem value) { handleChange(); spatem = std::move(value); }
    uint32_t getStationId() const { return spatem.stationId; }
    const IntersectionReference& getIntersection() const { return spatem.intersection; }
    uint8_t getGeometryRevision() const { return spatem.geometryRevision; }
    uint16_t getStatus() const { return spatem.status; }
    uint32_t getMinuteOfYear() const { return spatem.minuteOfYear; }
    uint16_t getMillisecondOfMinute() const { return spatem.millisecondOfMinute; }
    size_t getMovementsArraySize() const { return spatem.movements.size(); }
    const SignalMovement& getMovements(size_t index) const { return spatem.movements.at(index); }
    size_t getMinEndTimeArraySize() const { return getMovementsArraySize(); }
    int getMinEndTime(size_t index) const { return getMovements(index).getMinEndTime(); }
}}

cplusplus(SpatemPacket::copy) {{
    spatem = other.spatem;
}}

cplusplus(SpatemPacket::parsimPack) {{
    doParsimPacking(b, spatem);
}}

cplusplus(SpatemPacket::parsimUnpack) {{
    doParsimUnpacking(b, spatem);
}}
