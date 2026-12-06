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

class SignalMovement
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint8_t group;
    uint8_t phase @custom @nopack;
    int minEndTime @custom @nopack;
}

class SpatemPacket extends FieldsChunk
{
    @descriptor(readonly);
    @packetData;
    uint32_t stationId @custom @nopack;
    IntersectionReference intersection @custom @nopack;
    uint8_t geometryRevision @custom @nopack;
    uint16_t status @custom @nopack;
    uint32_t minuteOfYear @custom @nopack;
    uint16_t millisecondOfMinute @custom @nopack;
    SignalMovement movements[] @custom @nopack;
    int minEndTime[] @custom @nopack;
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
