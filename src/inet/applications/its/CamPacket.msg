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

class CamPacket extends FieldsChunk
{
    @descriptor(readonly);
    @packetData;
    // These fields expose the codec value stored below.
    uint32_t stationId @custom @nopack;
    uint16_t generationDeltaTime @custom @nopack;
    uint8_t stationType @custom @nopack;
    ReferencePosition position @custom @nopack;
    uint16_t heading @custom @nopack;
    uint16_t speed @custom @nopack;
    bool lowFrequency @custom @nopack;
    bool veryLowFrequency @custom @nopack;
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
