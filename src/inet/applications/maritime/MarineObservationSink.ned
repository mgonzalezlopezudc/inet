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
        @statistic[uniquePayloadBytes](source=uniquePayloadBytes; unit=B; record=sum,vector);
        @statistic[observationDelay](source=observationDelay; unit=s; record=histogram,vector; interpolationmode=none);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
