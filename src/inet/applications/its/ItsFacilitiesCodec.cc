//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/ItsFacilitiesCodec.h"

#include <algorithm>

#include "inet/applications/its/ItsFacilitiesConstraints.h"

namespace inet::its {

using namespace constraints;

ReferencePosition ReferencePosition::fromGeographic(const GeoCoord& geographic)
{
    ReferencePosition result;
    result.latitude = std::lround(geographic.latitude.get<deg>() * 1e7);
    result.longitude = std::lround(geographic.longitude.get<deg>() * 1e7);
    result.altitude = std::lround(std::clamp(geographic.altitude.get<m>() * 100, -100000.0, 800000.0));
    return result;
}

void ReferencePosition::encode(UperWriter& writer) const
{
    writer.integer(latitude, Latitude);
    writer.integer(longitude, Longitude);
    writer.integer(semiMajor, SemiAxisLength);
    writer.integer(semiMinor, SemiAxisLength);
    writer.integer(orientation, Wgs84AngleValue);
    writer.integer(altitude, AltitudeValue);
    writer.bits(altitudeConfidence, 4);
}

ReferencePosition ReferencePosition::decode(UperReader& reader)
{
    ReferencePosition result;
    result.latitude = reader.integer(Latitude);
    result.longitude = reader.integer(Longitude);
    result.semiMajor = reader.integer(SemiAxisLength);
    result.semiMinor = reader.integer(SemiAxisLength);
    result.orientation = reader.integer(Wgs84AngleValue);
    result.altitude = reader.integer(AltitudeValue);
    result.altitudeConfidence = reader.bits(4);
    return result;
}

void encodePduHeader(UperWriter& writer, uint8_t messageId, uint32_t stationId)
{
    writer.integer(2, OrdinalNumber1B);
    writer.integer(messageId, MessageId);
    writer.integer(stationId, StationId);
}

uint32_t decodePduHeader(UperReader& reader, uint8_t messageId)
{
    reader.expect(2, OrdinalNumber1B.width());
    reader.expect(messageId, MessageId.width());
    return reader.integer(StationId);
}

} // namespace inet::its
