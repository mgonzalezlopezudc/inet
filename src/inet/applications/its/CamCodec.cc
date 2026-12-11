//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/applications/its/ItsFacilitiesConstraints.h"

namespace inet::its {

using namespace constraints;

namespace {

constexpr int camMessageId = 2;
constexpr int veryLowFrequencyContainerId = 3;

void encodeHighFrequency(UperWriter& writer, const Cam& cam)
{
    writer.flag(false); // Root alternative of HighFrequencyContainer.
    writer.flag(cam.isRoadsideUnit());
    if (cam.isRoadsideUnit())
        writer.bits(0, 2); // No RSU extensions or protected communication zones.
    else {
        writer.bits(0, 7); // No optional vehicle measurements.
        writer.integer(cam.heading, Wgs84AngleValue);
        writer.integer(127, HeadingConfidence);
        writer.integer(cam.speed, SpeedValue);
        writer.integer(127, SpeedConfidence);
        writer.bits(0, 2); // Forward direction.
        writer.integer(1023, VehicleLengthValue);
        writer.bits(0, 3); // No trailer.
        writer.integer(62, VehicleWidth);
        writer.integer(161, AccelerationValue);
        writer.integer(102, AccelerationConfidence);
        writer.integer(1023, CurvatureValue);
        writer.bits(7, 3); // Curvature confidence unavailable.
        writer.bits(2, 3); // Curvature calculation mode unavailable (root).
        writer.integer(32767, YawRateValue);
        writer.bits(8, 4); // Yaw rate confidence unavailable.
    }
}

void decodeHighFrequency(UperReader& reader, Cam& cam)
{
    reader.expect(0, 1);
    reader.expect(cam.isRoadsideUnit(), 1);
    if (cam.isRoadsideUnit())
        reader.expect(0, 2);
    else {
        reader.expect(0, 7);
        cam.heading = reader.integer(Wgs84AngleValue);
        reader.integer(HeadingConfidence);
        cam.speed = reader.integer(SpeedValue);
        reader.integer(SpeedConfidence);
        reader.integer({0, 2}); // DriveDirection.
        reader.integer(VehicleLengthValue);
        reader.integer({0, 4}); // VehicleLengthConfidenceIndication.
        reader.integer(VehicleWidth);
        reader.integer(AccelerationValue);
        reader.integer(AccelerationConfidence);
        reader.integer(CurvatureValue);
        reader.bits(3);
        reader.expect(0, 1); // CurvatureCalculationMode extension marker.
        reader.integer({0, 2});
        reader.integer(YawRateValue);
        reader.integer({0, 8});
    }
}

void encodeVeryLowFrequency(UperWriter& writer)
{
    UperWriter container;
    container.bits(0, 4); // No extensions or optional vehicle details.
    UperWriter wrapped;
    wrapped.bits(0, 4); // Root length range (1..8), one container.
    // The ExtensionContainers table constrains the identifier to its root range.
    wrapped.integer(veryLowFrequencyContainerId, ExtensionContainerId);
    wrapped.octets(container.bytes());
    writer.bits(0, 7); // Normally small length of one extension presence bit.
    writer.flag(true);
    writer.octets(wrapped.bytes());
}

void decodeVeryLowFrequency(UperReader& reader)
{
    reader.expect(1, 8); // One extension addition, present.
    UperReader wrapped(reader.octets());
    wrapped.expect(0, 4); // One container within the root length range.
    wrapped.expect(veryLowFrequencyContainerId - 1, ExtensionContainerId.width());
    UperReader container(wrapped.octets());
    container.expect(0, 4);
    container.finish();
    wrapped.finish();
}

}

std::vector<uint8_t> Cam::encode() const
{
    if ((stationType != 5 && !isRoadsideUnit()) || (isRoadsideUnit() && (lowFrequency || veryLowFrequency)))
        throw cRuntimeError("Unsupported CAM station type or container");
    UperWriter writer;
    encodePduHeader(writer, camMessageId, stationId);
    writer.integer(generationDeltaTime, GenerationDeltaTime);
    writer.flag(veryLowFrequency);
    writer.flag(lowFrequency);
    writer.bits(0, 2); // No special vehicle container and no basic container extensions.
    writer.integer(stationType, TrafficParticipantType);
    position.encode(writer);
    encodeHighFrequency(writer, *this);
    if (lowFrequency) {
        writer.bits(0, 1); // Root low-frequency container.
        writer.bits(0, 4); // Default vehicle role.
        writer.bits(0, 8); // No exterior lights active.
        writer.bits(0, 6); // Empty Path (root length range 0..40).
    }
    if (veryLowFrequency)
        encodeVeryLowFrequency(writer);
    return writer.bytes();
}

Cam Cam::decode(const std::vector<uint8_t>& bytes)
{
    UperReader reader(bytes);
    Cam cam;
    cam.stationId = decodePduHeader(reader, camMessageId);
    cam.generationDeltaTime = reader.integer(GenerationDeltaTime);
    cam.veryLowFrequency = reader.flag();
    cam.lowFrequency = reader.flag();
    reader.expect(0, 2);
    cam.stationType = reader.integer(TrafficParticipantType);
    if ((cam.stationType != 5 && !cam.isRoadsideUnit()) || (cam.isRoadsideUnit() && (cam.lowFrequency || cam.veryLowFrequency)))
        throw cRuntimeError("Unsupported CAM station type or container");
    cam.position = ReferencePosition::decode(reader);
    decodeHighFrequency(reader, cam);
    if (cam.lowFrequency) {
        reader.expect(0, 5); // Root alternative, default vehicle role.
        reader.bits(8); // Exterior lights.
        reader.expect(0, 6); // Empty path.
    }
    if (cam.veryLowFrequency)
        decodeVeryLowFrequency(reader);
    reader.finish();
    return cam;
}

} // namespace inet::its
