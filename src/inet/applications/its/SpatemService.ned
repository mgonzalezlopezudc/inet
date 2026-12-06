//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

// Publishes an application's intersection signal phase and timing snapshot once per trigger.
simple SpatemService extends SimpleModule
{
    parameters:
        int stationId;
        @class(SpatemService);
        @display("i=block/app");
        @signal[spatemSubmitted](type=inet::Packet);
        @signal[spatemReceived](type=inet::Packet);
        @statistic[spatemSubmitted](record=count);
        @statistic[spatemReceived](record=count);
    gates:
        input lowerLayerIn;
        output lowerLayerOut;
}
