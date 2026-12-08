//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

import inet.common.SimpleModule;

// Active star for one FlexRay channel with independent branch isolation.
simple FlexRayActiveStar extends SimpleModule
{
    parameters:
        bool initiallyAsleep = default(false);
        string disabledBranches = default(""); // Space-separated zero-based branch indices.
        double forwardingDelay @unit(s) = default(100ns);
        double setupWindow @unit(s) = default(500ns);
        double wakeupReactionTime @unit(s) = default(70us);
        @class(::inet::flexray::FlexRayActiveStar);
        @signal[starWakeupDetected](type=long);
        @signal[starState](type=long);
        @signal[branchForwarded](type=cPacket);
        @signal[branchShortened](type=long);
        @signal[branchStateChanged](type=long);
        @statistic[branchStateChanged](record=vector?);
    gates:
        inout branch[];
}
