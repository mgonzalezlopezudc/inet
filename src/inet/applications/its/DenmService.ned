//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

// ETSI Release 2 stationary-vehicle event dissemination over circular GeoBroadcast.
simple DenmService extends SimpleModule
{
    parameters:
        int stationId = default(0);
        bool roadsideUnit = default(false);
        string positionModule = default("^.position");
        int trafficClass = default(0);
        @class(DenmService);
        @display("i=block/app");
        @signal[denmSubmitted](type=inet::Packet);
        @signal[denmReceived](type=inet::Packet);
        @signal[denmExpired](type=long);
        @statistic[denmSubmitted](record=count);
        @statistic[denmReceived](record=count);
        @statistic[denmExpired](record=count);
    gates:
        input lowerLayerIn;
        output lowerLayerOut;
}
