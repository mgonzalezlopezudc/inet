// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimejanus;

import inet.common.SimpleModule;

// Maps one validated JANUS baseline event to a locally timestamped observation.
simple MarineJanusEventMapper extends SimpleModule
{
    parameters:
        int sourceId;
        string forwarderModule; // Relative path to the collocated MarineJanusUdpForwarder.
        @class(::inet::maritimejanus::MarineJanusEventMapper);
        @display("i=block/process");
        @signal[baselineReceived](type=inet::Packet);
        @signal[unsupportedEvent](type=long);
        @signal[unrepresentableTime](type=long);
        @signal[generated](type=long);
        @statistic[baselineReceived](source=baselineReceived; record=count);
        @statistic[unsupportedEvent](source=unsupportedEvent; record=sum);
        @statistic[unrepresentableTime](source=unrepresentableTime; record=sum);
        @statistic[generated](source=generated; record=sum);
    gates:
        input packetIn;
}
