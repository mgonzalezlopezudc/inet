//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

// Replays a fixed offered load at an ITS-G5 interface and records delivery.
simple ItsG5ReplayEndpoint extends SimpleModule
{
    parameters:
        int packetCount = default(0);
        int payloadBytes @unit(B) = default(1200B);
        double startTime @unit(s) = default(120ms);
        double packetInterval @unit(s) = default(4ms);
        int trafficClass = default(2);
        string radioModule;
        string channelAccessModule;
        @class(ItsG5ReplayEndpoint);
        @display("i=block/app");
    gates:
        input in;
        output out;
}
