// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimejanus;

import inet.common.SimpleModule;

// Maps one validated JANUS baseline event to a locally timestamped observation.
simple MarineJanusEventMapper extends SimpleModule
{
    parameters:
        int sourceId; // Source identifier carried in the observation header.
        string forwarderModule; // Relative path to the collocated MarineJanusUdpForwarder.
        @class(::inet::maritimejanus::MarineJanusEventMapper);
        @display("i=maritime/protocol_adapter");
        @signal[baselineReceived](type=inet::Packet); // Baseline JANUS packet presented to the application.
        @signal[unsupportedEvent](type=long); // JANUS messages outside the supported observation mapping.
        @signal[unrepresentableTime](type=long); // Events whose timestamp cannot be encoded in whole nanoseconds.
        @signal[generated](type=long); // Observation records created locally, before end-to-end delivery.
        @statistic[baselineReceived](source=baselineReceived; record=count); // Baseline JANUS packet presented to the application.
        @statistic[unsupportedEvent](source=unsupportedEvent; record=sum); // JANUS messages outside the supported observation mapping.
        @statistic[unrepresentableTime](source=unrepresentableTime; record=sum); // Events whose timestamp cannot be encoded in whole nanoseconds.
        @statistic[generated](source=generated; record=sum); // Observation records created locally, before end-to-end delivery.
    gates:
        input packetIn; // Baseline JANUS messages to map to observations.
}
