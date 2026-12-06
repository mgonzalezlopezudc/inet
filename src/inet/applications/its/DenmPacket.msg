//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.applications.its.ReferencePosition;
import inet.common.packet.chunk.Chunk;

cplusplus {{
namespace inet::its {
void doParsimPacking(omnetpp::cCommBuffer *buffer, const Denm& denm);
void doParsimUnpacking(omnetpp::cCommBuffer *buffer, Denm& denm);
}
}}

namespace inet::its;

struct DenmActionId
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint32_t stationId;
    uint16_t sequenceNumber;
}

struct RelativePosition
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    int32_t latitude;
    int32_t longitude;
    int16_t altitude;
}

class DenmPacket extends FieldsChunk
{
    @descriptor(readonly);
    @packetData;
    // These fields expose the codec value stored below.
    DenmActionId actionId @custom @nopack;
    int64_t detectionTime @custom @nopack;
    int64_t referenceTime @custom @nopack;
    ReferencePosition eventPosition @custom @nopack;
    uint32_t validityDuration @custom @nopack;
    uint8_t stationType @custom @nopack;
    bool cancellation @custom @nopack;
    uint8_t informationQuality @custom @nopack;
    uint8_t subCause @custom @nopack;
    RelativePosition approachingPath[] @custom @nopack;
}

cplusplus(DenmPacket) {{
  private:
    Denm denm;

  public:
    explicit DenmPacket(const Denm& denm);
    const Denm& getDenm() const { return denm; }
    void setDenm(const Denm& value)
    {
        handleChange();
        denm = value;
    }

    const DenmActionId& getActionId() const { return denm.actionId; }
    int64_t getDetectionTime() const { return denm.detectionTime; }
    int64_t getReferenceTime() const { return denm.referenceTime; }
    const ReferencePosition& getEventPosition() const { return denm.eventPosition; }
    uint32_t getValidityDuration() const { return denm.validityDuration; }
    uint8_t getStationType() const { return denm.stationType; }
    bool getCancellation() const { return denm.cancellation; }
    uint8_t getInformationQuality() const { return denm.informationQuality; }
    uint8_t getSubCause() const { return denm.subCause; }
    size_t getApproachingPathArraySize() const { return denm.approachingPath.size(); }
    const RelativePosition& getApproachingPath(size_t index) const { return denm.approachingPath.at(index); }
}}

cplusplus(DenmPacket::copy) {{
    denm = other.denm;
}}

cplusplus(DenmPacket::parsimPack) {{
    doParsimPacking(b, denm);
}}

cplusplus(DenmPacket::parsimUnpack) {{
    doParsimUnpacking(b, denm);
}}
