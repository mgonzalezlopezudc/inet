//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.TagBase;

namespace inet::flexray;

//
// Transmit buffer request tag attached by a host application to packets sent to ~FlexRayController.
//
// Identifies one configured transmit buffer by `(slotId, channel, cycleRepetition, cycleOffset)`
// to update its payload or invalidate its stored data. An invalidation
// (`invalidate = true`) clears the buffer and carries no payload.
//
// @see ~FlexRayInd, ~FlexRayController, ~FlexRayDemoApp
//
class FlexRayReq extends TagBase
{
    int slotId; // Target static or dynamic slot identifier (`1..2047`).
    int channel; // Zero-based FlexRay channel index (`0` for Channel A, `1` for Channel B).
    int cycleRepetition = 1; // Cycle-multiplexing repetition period matching the configured transmit buffer.
    int cycleOffset = 0; // Cycle-multiplexing offset within `[0, cycleRepetition - 1]` matching the configured transmit buffer.
    bool invalidate = false; // When `true`, marks the target transmit buffer invalid instead of updating its payload.
}

//
// Reception indication tag attached by ~FlexRayController to non-null frame payloads delivered to the host application.
//
// @see ~FlexRayReq, ~FlexRayController, ~FlexRayDemoApp
//
class FlexRayInd extends TagBase
{
    int slotId; // Static or dynamic slot identifier (`1..2047`) in which the frame was received.
    int channel; // Zero-based FlexRay channel index (`0` for Channel A, `1` for Channel B) on which the frame arrived.
    int cycleCount; // Communication cycle counter (`0..63`) carried in the received frame header.
}
