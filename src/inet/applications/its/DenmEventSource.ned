//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

// Trigger a stationary-vehicle event at a configured geographic location.
simple DenmEventSource extends SimpleModule
{
    parameters:
        string denmModule = default("^.denm");
        double triggerTime @unit(s) = default(-1s);
        double latitude @unit(deg) = default(0deg);
        double longitude @unit(deg) = default(0deg);
        int radius @unit(m) = default(35m);
        int validity @unit(s) = default(2s);
        double repetitionInterval @unit(s) = default(250ms);
        double repetitionDuration @unit(s) = default(1s);
        @class(DenmEventSource);
        @display("i=block/source");
}
