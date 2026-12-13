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

/**
 * Application-level FlexRay stream lifecycle and reception outcome event.
 *
 * Emitted by FlexRayDemoApp via the `applicationEvent` signal for tracing
 * identified payload generation, validation, policy filtering, and rejection.
 */
class INET_API FlexRayApplicationEvent : public cObject
{
  public:
    /**
     * Outcome category of an application-level FlexRay stream event.
     */
    enum class Kind {
        /// A new identified application payload was generated for transmission.
        GENERATED,
        /// A received identified application payload passed format and stream checks.
        RECEIVED,
        /// A received identified payload was accepted by the configured reception policy.
        ACCEPTED,
        /// A received payload failed validation (e.g., short length, size mismatch, or unexpected stream ID).
        REJECTED,
        /// A received payload was suppressed under LATEST_VALUE policy due to an equal sequence number.
        EQUAL_SEQUENCE_SUPPRESSED,
        /// A received payload was suppressed under LATEST_VALUE policy due to an older sequence number.
        OBSOLETE_SUPPRESSED
    };

    /// Classification of this application event.
    Kind kind = Kind::GENERATED;
    /// Stream identifier associated with the event, if decoded or generated.
    std::optional<uint32_t> streamId;
    /// Per-stream message sequence number, if decoded or generated.
    std::optional<uint32_t> sequence;
    /// Zero-based FlexRay channel index (`0` for A, `1` for B), or `-1` when not channel-specific.
    int channel = -1;
    /// Application payload size in bytes excluding the 8-byte identity header, if applicable.
    std::optional<int> usefulBytes;
    /// Short diagnostic label describing why a payload was rejected, when @ref kind is @ref Kind::REJECTED.
    std::string rejectionReason;
};

} // namespace inet::flexray

#endif
