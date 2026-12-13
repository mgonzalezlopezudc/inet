//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;

namespace inet::flexray;

//
// Host-to-controller Protocol Operation Control (POC) commands issued via ~FlexRayCommandReq.
//
// @see ~FlexRayCommandReq, ~FlexRayController
//
enum FlexRayHostCommand
{
    FLEXRAY_CONFIG = 0; // Transition controller from `READY` to `CONFIG` (or remain in `CONFIG`) for configuration changes.
    FLEXRAY_SELECT_WAKEUP_CHANNEL = 1; // Select the wakeup channel (`0` for Channel A, `1` for Channel B) while in `CONFIG`.
    FLEXRAY_CONFIG_COMPLETE = 2; // Complete configuration in `CONFIG` state and transition to `READY`.
    FLEXRAY_WAKEUP = 3; // Initiate the wakeup sequence on the selected wakeup channel from `READY`.
    FLEXRAY_ENABLE_DRIVER = 4; // Enable the local bus driver for the specified channel (`0` for Channel A, `1` for Channel B).
    FLEXRAY_ALLOW_COLDSTART = 5; // Lift coldstart inhibition on a key-slot node so it may lead startup.
    FLEXRAY_RUN = 6; // Start cluster startup or integration from `READY` when at least one bus driver is awake.
}

//
// Outcome codes reported when a controller wakeup procedure completes.
//
// @see ~FlexRayStatusInd, ~FlexRayHostStatus, ~FlexRayController
//
enum FlexRayWakeupStatus
{
    FLEXRAY_RECEIVED_HEADER = 1; // Valid frame header decoded while listening before sending wakeup symbols.
    FLEXRAY_RECEIVED_WUP = 2; // Remote wakeup pattern detected on the selected wakeup channel while listening.
    FLEXRAY_COLLISION_HEADER = 3; // Valid frame header decoded during collision resolution after wakeup collision.
    FLEXRAY_COLLISION_WUP = 4; // Wakeup pattern detected during collision resolution after wakeup collision.
    FLEXRAY_COLLISION_UNKNOWN = 5; // Wakeup collision detection timed out without identifying a header or wakeup pattern.
    FLEXRAY_TRANSMITTED = 6; // Full configured wakeup pattern (`pWakeupPattern` symbols) transmitted without collision.
}

//
// Controller-to-host status event types delivered via ~FlexRayStatusInd.
//
// @see ~FlexRayStatusInd, ~FlexRayWakeupStatus, ~FlexRayController
//
enum FlexRayHostStatus
{
    FLEXRAY_WAKEUP_COMPLETE = 0; // Active wakeup sequence finished; `result` carries a ~FlexRayWakeupStatus value.
    FLEXRAY_REMOTE_WAKEUP = 1; // Remote wakeup pattern detected on an attached sleeping channel.
}

//
// Control tag attached to host-to-controller command messages sent to ~FlexRayController.
//
// @see ~FlexRayHostCommand, ~FlexRayStatusInd, ~FlexRayController
//
class FlexRayCommandReq extends TagBase
{
    FlexRayHostCommand command; // Host command code to execute on the controller.
    int channel; // Zero-based channel index (`0` for Channel A, `1` for Channel B) for channel-scoped commands.
}

//
// Indication tag attached to controller-to-host status messages sent from ~FlexRayController.
//
// @see ~FlexRayHostStatus, ~FlexRayWakeupStatus, ~FlexRayCommandReq, ~FlexRayController
//
class FlexRayStatusInd extends TagBase
{
    FlexRayHostStatus status; // Controller status event kind.
    int channel; // Zero-based channel index (`0` for Channel A, `1` for Channel B) associated with the event.
    int result; // Outcome code (carries a ~FlexRayWakeupStatus value when `status` is `FLEXRAY_WAKEUP_COMPLETE`; `0` otherwise).
}
