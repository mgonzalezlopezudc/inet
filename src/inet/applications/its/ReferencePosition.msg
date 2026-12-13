//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;

cplusplus {{
#include "inet/applications/its/ItsFacilitiesCodec.h"
}}

namespace inet::its;

//
// ETSI TS 102 894-2 / ASN.1 `ReferencePosition` geographic coordinate and confidence ellipse.
//
// Used by ~CamPacket and ~DenmPacket to represent WGS-84 position, horizontal
// confidence ellipse, and altitude with standard unavailable sentinel values.
//
// @see ~CamPacket, ~DenmPacket
//
struct ReferencePosition
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    int32_t latitude; // WGS-84 latitude in 1e-7 degrees (`900000001` = unavailable).
    int32_t longitude; // WGS-84 longitude in 1e-7 degrees (`1800000001` = unavailable).
    uint16_t semiMajor; // Position confidence ellipse semi-major axis in centimeters (`4095` = unavailable).
    uint16_t semiMinor; // Position confidence ellipse semi-minor axis in centimeters (`4095` = unavailable).
    uint16_t orientation; // Confidence ellipse orientation clockwise from north in 0.1 degrees (`3601` = unavailable).
    int32_t altitude; // Altitude above WGS-84 ellipsoid in centimeters (`800001` = unavailable).
    uint8_t altitudeConfidence; // Altitude confidence enumeration index (`15` = unavailable).
}
