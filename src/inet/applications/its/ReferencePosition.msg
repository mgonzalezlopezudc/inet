//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;

cplusplus {{
#include "inet/applications/its/ItsFacilitiesCodec.h"
}}

namespace inet::its;

struct ReferencePosition
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    int32_t latitude;
    int32_t longitude;
    uint16_t semiMajor;
    uint16_t semiMinor;
    uint16_t orientation;
    int32_t altitude;
    uint8_t altitudeConfidence;
}
