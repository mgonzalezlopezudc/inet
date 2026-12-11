// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Generates a finite sequence of timestamped UDP observation records.
simple MarineObservationSource extends SimpleModule like IApp
{
    parameters:
        string localAddress;
        int localPort;
        string destAddress;
        int destPort;
        int sourceId;
        string payload = default("");
        int maxPayloadBytes @unit(B) = default(1449B);
        int recordCount = default(1);
        double startTime @unit(s) = default(1s);
        double sendInterval @unit(s) = default(1s);
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineObservationSource);
        @lifecycleSupport;
        @display("i=block/source");
        @signal[packetSent](type=inet::Packet);
        @signal[generated](type=long);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
