//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

cplusplus {{
#include "inet/applications/its/ItsInfrastructureMessages.h"
}}

namespace inet::its;

class IntersectionReference
{
    @existingClass;
    @descriptor(readonly);
    @packetData;
    uint16_t id;
    int region @custom @nopack;
}
