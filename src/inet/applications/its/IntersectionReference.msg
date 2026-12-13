//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

cplusplus {{
#include "inet/applications/its/ItsInfrastructureMessages.h"
}}

namespace inet::its;

//
// Globally unique SAE J2735 / ETSI intersection identifier used by MAPEM and SPATEM.
//
// Combines a required 16-bit local intersection ID with an optional regional
// road regulator identifier.
//
// @see ~MapemPacket, ~SpatemPacket
//
class IntersectionReference
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint16_t id; // 16-bit intersection identifier within the regulator region.
    int region @custom @nopack; // Optional 16-bit road regulator identifier, or `-1` if absent.
}
