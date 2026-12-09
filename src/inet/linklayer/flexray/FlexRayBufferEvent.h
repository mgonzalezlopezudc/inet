//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYBUFFEREVENT_H
#define __INET_FLEXRAYBUFFEREVENT_H

#include <cstdint>
#include <optional>
#include <string>

#include "inet/linklayer/flexray/FlexRayClusterConfiguration.h"

namespace inet::flexray {

class INET_API FlexRayBufferEvent : public cObject
{
  public:
    enum class Kind {
        BUFFER_UPDATED,
        BUFFER_INVALIDATED,
        SNAPSHOT_SELECTED,
        SNAPSHOT_RESOLVED,
        BUFFER_CLEARED,
        WRITE_REJECTED
    };

    Kind kind = Kind::BUFFER_UPDATED;
    std::optional<FlexRayBufferKey> key;
    std::optional<uint64_t> version;
    std::optional<uint64_t> previousValidVersion;
    std::optional<bool> frameSent;
    std::string reason;
};

} // namespace inet::flexray

#endif
