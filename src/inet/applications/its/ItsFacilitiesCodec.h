//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSFACILITIESCODEC_H
#define __INET_ITSFACILITIESCODEC_H

#include <tuple>

#include "inet/applications/its/Uper.h"
#include "inet/common/geometry/common/GeographicCoordinateSystem.h"

namespace inet::its {

struct ReferencePosition
{
    int32_t latitude = 900000001;
    int32_t longitude = 1800000001;
    uint16_t semiMajor = 4095;
    uint16_t semiMinor = 4095;
    uint16_t orientation = 3601;
    int32_t altitude = 800001;
    uint8_t altitudeConfidence = 15;

    static ReferencePosition fromGeographic(const GeoCoord& geographic);
    void encode(UperWriter& writer) const;
    static ReferencePosition decode(UperReader& reader);
};

struct INET_API Cam
{
    static constexpr int port = 2001;

    uint32_t stationId = 0;
    uint16_t generationDeltaTime = 0;
    uint8_t stationType = 5;
    ReferencePosition position;
    uint16_t heading = 3601;
    uint16_t speed = 16383;
    bool lowFrequency = false;
    bool veryLowFrequency = false;

    bool isRoadsideUnit() const { return stationType == 15; }
    std::vector<uint8_t> encode() const;
    static Cam decode(const std::vector<uint8_t>& bytes);
};

struct DenmActionId
{
    uint32_t stationId = 0;
    uint16_t sequenceNumber = 0;

    bool operator<(const DenmActionId& other) const
    {
        return std::tie(stationId, sequenceNumber) < std::tie(other.stationId, other.sequenceNumber);
    }
};

struct RelativePosition
{
    int32_t latitude = 0;
    int32_t longitude = 0;
    int16_t altitude = 0;
};

class INET_API Denm
{
  public:
    static constexpr int port = 2002;
    static constexpr int defaultValidity = 600;

    DenmActionId actionId;
    int64_t detectionTime = 0;
    int64_t referenceTime = 0;
    ReferencePosition eventPosition;
    uint32_t validityDuration = defaultValidity;
    uint8_t stationType = 5;
    bool cancellation = false;
    uint8_t informationQuality = 7;
    uint8_t subCause = 2;
    std::vector<RelativePosition> approachingPath;

    std::vector<uint8_t> encode() const;
    static Denm decode(const std::vector<uint8_t>& bytes);
};

void encodePduHeader(UperWriter& writer, uint8_t messageId, uint32_t stationId);
uint32_t decodePduHeader(UperReader& reader, uint8_t messageId);

} // namespace inet::its

#endif
