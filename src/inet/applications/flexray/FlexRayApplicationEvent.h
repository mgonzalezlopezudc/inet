//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYAPPLICATIONEVENT_H
#define __INET_FLEXRAYAPPLICATIONEVENT_H

#include <cstdint>
#include <optional>
#include <string>

#include "inet/common/INETDefs.h"

namespace inet::flexray {

class INET_API FlexRayApplicationEvent : public cObject
{
  public:
    enum class Kind {
        GENERATED,
        RECEIVED,
        ACCEPTED,
        REJECTED,
        EQUAL_SEQUENCE_SUPPRESSED,
        OBSOLETE_SUPPRESSED
    };

    Kind kind = Kind::GENERATED;
    std::optional<uint32_t> streamId;
    std::optional<uint32_t> sequence;
    int channel = -1;
    std::optional<int> usefulBytes;
    std::string rejectionReason;
};

} // namespace inet::flexray

#endif
