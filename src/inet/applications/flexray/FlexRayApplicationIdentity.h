//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYAPPLICATIONIDENTITY_H
#define __INET_FLEXRAYAPPLICATIONIDENTITY_H

#include <cstdint>
#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::flexray {

struct INET_API FlexRayApplicationMessageHeader
{
    uint32_t streamId = 0;
    uint32_t sequence = 0;
};

INET_API std::vector<uint8_t> encodeIdentifiedApplicationPayload(uint32_t streamId, uint32_t sequence, int payloadBytes);
INET_API std::optional<FlexRayApplicationMessageHeader> decodeIdentifiedApplicationHeader(const std::vector<uint8_t>& bytes);

} // namespace inet::flexray

#endif
