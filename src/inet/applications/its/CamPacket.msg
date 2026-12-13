//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.applications.its.ReferencePosition;
import inet.common.packet.chunk.Chunk;

cplusplus {{
namespace inet::its {
void doParsimPacking(omnetpp::cCommBuffer *buffer, const Cam& cam);
void doParsimUnpacking(omnetpp::cCommBuffer *buffer, Cam& cam);
}
}}

namespace inet::its;

//
// ETSI TS 103 900 Release 2 Cooperative Awareness Message (CAM) PDU chunk.
//
// Wraps a UPER-serializable `inet::its::Cam` payload for ~CamService over
// BTP-B (port 2001) and exposes read-only descriptor fields reflecting the
// encoded CAM values.
//
// @see ~CamService, ~CamTransmissionTag, ~ReferencePosition
//
class CamPacket extends FieldsChunk
{
    @descriptor(readonly);
    @packetData;
    uint32_t stationId @custom @nopack; // Originating 32-bit ITS station identifier.
    uint16_t generationDeltaTime @custom @nopack; // Generation `TimestampIts` modulo 65536 ms.
    uint8_t stationType @custom @nopack; // ETSI `TrafficParticipantType` (5 = passenger car, 15 = RSU).
    ReferencePosition position @custom @nopack; // Basic container ~ReferencePosition of the originating station.
    uint16_t heading @custom @nopack; // Heading clockwise from true north in 0.1 degrees (0..3599, or 3601 = unavailable).
    uint16_t speed @custom @nopack; // Ground speed in 0.01 m/s (0..16382, or 16383 = unavailable).
    bool lowFrequency @custom @nopack; // True when the LowFrequencyContainer is included in the PDU.
    bool veryLowFrequency @custom @nopack; // True when the VeryLowFrequency extension container is included in the PDU.
}

cplusplus(CamPacket) {{
  private:
    Cam cam;

  public:
    explicit CamPacket(const Cam& cam);
    const Cam& getCam() const { return cam; }
    void setCam(const Cam& value)
    {
        handleChange();
        cam = value;
    }

    uint32_t getStationId() const { return cam.stationId; }
    uint16_t getGenerationDeltaTime() const { return cam.generationDeltaTime; }
    uint8_t getStationType() const { return cam.stationType; }
    const ReferencePosition& getPosition() const { return cam.position; }
    uint16_t getHeading() const { return cam.heading; }
    uint16_t getSpeed() const { return cam.speed; }
    bool getLowFrequency() const { return cam.lowFrequency; }
    bool getVeryLowFrequency() const { return cam.veryLowFrequency; }
}}

cplusplus(CamPacket::copy) {{
    cam = other.cam;
}}

cplusplus(CamPacket::parsimPack) {{
    doParsimPacking(b, cam);
}}

cplusplus(CamPacket::parsimUnpack) {{
    doParsimUnpacking(b, cam);
}}
