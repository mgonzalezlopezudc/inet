// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Receives observation records and counts unique identities and duplicates.
simple MarineObservationSink extends SimpleModule like IApp
{
    parameters:
        string localAddress = default("");
        int localPort;
        int maxPayloadBytes @unit(B) = default(1449B);
        bool numericPayload = default(false); // Validate numeric readings on this configured application port.
        int maxBatchItems = default(0); // A positive value selects the separate batch format on this port.
        int maxOuterRecords = default(1024);
        int maxBatchItemHistory = default(1024);
        double maxItemAge @unit(s) = default(30s);
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineObservationSink);
        @lifecycleSupport;
        @display("i=block/sink");
        @signal[packetReceived](type=inet::Packet);
        @signal[unique](type=long);
        @signal[duplicates](type=long);
        @signal[conflicts](type=long);
        @signal[malformed](type=long);
        @signal[uniquePayloadBytes](type=long);
        @signal[observationDelay](type=simtime_t);
        @signal[batchItemReceived](type=inet::Packet);
        @statistic[uniquePayloadBytes](source=uniquePayloadBytes; unit=B; record=sum,vector);
        @statistic[observationDelay](source=observationDelay; unit=s; record=histogram,vector; interpolationmode=none);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
