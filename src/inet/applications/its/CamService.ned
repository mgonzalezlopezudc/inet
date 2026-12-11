//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

// ETSI Release 2 cooperative awareness for passenger cars and roadside units.
simple CamService extends SimpleModule
{
    parameters:
        bool generationEnabled = default(true);
        int stationId = default(0);
        bool roadsideUnit = default(false);
        string positionModule = default("^.position");
        string radioModule = default("^.wlan.radio");
        string congestionSourceModule = default(""); // Optional ItsG5Dcc source for generating vehicles.
        int trafficClass = default(2);
        double checkInterval @unit(s) = default(100ms);
        double dccMinimumInterval @unit(s) = default(100ms);
        double roadsideInterval @unit(s) = default(500ms);
        @class(CamService);
        @display("i=block/app");
        @signal[camGenerated](type=inet::Packet);
        @signal[camTransmitted](type=inet::Packet);
        @signal[camReceived](type=inet::Packet);
        @statistic[camGenerated](record=count);
        @statistic[camTransmitted](record=count);
        @statistic[camReceived](record=count);
    gates:
        input lowerLayerIn;
        output lowerLayerOut;
}
