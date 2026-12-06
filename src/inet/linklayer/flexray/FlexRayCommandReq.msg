//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;

namespace inet::flexray;

enum FlexRayHostCommand
{
    FLEXRAY_CONFIG = 0;
    FLEXRAY_SELECT_WAKEUP_CHANNEL = 1;
    FLEXRAY_CONFIG_COMPLETE = 2;
    FLEXRAY_WAKEUP = 3;
    FLEXRAY_ENABLE_DRIVER = 4;
    FLEXRAY_ALLOW_COLDSTART = 5;
    FLEXRAY_RUN = 6;
}

enum FlexRayWakeupStatus
{
    FLEXRAY_RECEIVED_HEADER = 1;
    FLEXRAY_RECEIVED_WUP = 2;
    FLEXRAY_COLLISION_HEADER = 3;
    FLEXRAY_COLLISION_WUP = 4;
    FLEXRAY_COLLISION_UNKNOWN = 5;
    FLEXRAY_TRANSMITTED = 6;
}

enum FlexRayHostStatus
{
    FLEXRAY_WAKEUP_COMPLETE = 0;
    FLEXRAY_REMOTE_WAKEUP = 1;
}

class FlexRayCommandReq extends TagBase
{
    FlexRayHostCommand command;
    int channel;
}

class FlexRayStatusInd extends TagBase
{
    FlexRayHostStatus status;
    int channel;
    int result;
}
