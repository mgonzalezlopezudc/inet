//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

// Publishes one intersection's lane geometry over single-hop BTP-B.
simple MapemService extends SimpleModule
{
    parameters:
        int stationId;
        double repeatInterval @unit(s) = default(1s);
        @class(MapemService);
        @display("i=block/app");
        @signal[mapemSubmitted](type=inet::Packet);
        @signal[mapemReceived](type=inet::Packet);
        @statistic[mapemSubmitted](record=count);
        @statistic[mapemReceived](record=count);
    gates:
        input lowerLayerIn;
        output lowerLayerOut;
}
