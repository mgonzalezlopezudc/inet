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

/**
 * Event describing a FlexRay controller transmit-buffer state transition or host write outcome.
 *
 * Emitted by FlexRayController via the `bufferEvent` signal to trace host writes,
 * slot-start snapshot latching, snapshot completion, buffer clearing, and rejections.
 */
class INET_API FlexRayBufferEvent : public cObject
{
  public:
    /**
     * Transmit-buffer lifecycle or host-write event kind.
     */
    enum class Kind {
        /// Host successfully wrote a new valid payload version into the transmit buffer.
        BUFFER_UPDATED,
        /// Host explicitly invalidated the transmit buffer.
        BUFFER_INVALIDATED,
        /// Controller latched the current valid buffer version at slot start for frame assembly.
        SNAPSHOT_SELECTED,
        /// Controller resolved a previously latched snapshot at slot end or schedule cancellation.
        SNAPSHOT_RESOLVED,
        /// Controller cleared a valid buffer after single-shot transmission or lifecycle shutdown.
        BUFFER_CLEARED,
        /// Host write was rejected due to missing metadata, unconfigured buffer, or invalid payload size.
        WRITE_REJECTED
    };

    /// Classification of this buffer event.
    Kind kind = Kind::BUFFER_UPDATED;
    /// Key identifying the target transmit buffer, if resolved.
    std::optional<FlexRayBufferKey> key;
    /// Buffer version associated with an update, invalidation, or snapshot event.
    std::optional<uint64_t> version;
    /// Previously valid buffer version replaced or cleared by this transition, if any.
    std::optional<uint64_t> previousValidVersion;
    /// Whether the latched frame was actually sent on the wire for @ref Kind::SNAPSHOT_RESOLVED.
    std::optional<bool> frameSent;
    /// Diagnostic reason for @ref Kind::BUFFER_CLEARED or @ref Kind::WRITE_REJECTED.
    std::string reason;
};

} // namespace inet::flexray

#endif
