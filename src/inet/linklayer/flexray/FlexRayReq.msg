//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.TagBase;

namespace inet::flexray;

// Selects one buffer by its configured key. An invalidation carries no payload.
class FlexRayReq extends TagBase
{
    int slotId;
    int channel;
    int cycleRepetition = 1;
    int cycleOffset = 0;
    bool invalidate = false;
}

class FlexRayInd extends TagBase
{
    int slotId;
    int channel;
    int cycleCount;
}
