// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Terminates one UDP hop and submits validated observation records to another.
// The forwarding queue serves one record per interval during availability.
//
simple MarineObservationGateway extends SimpleModule like IApp
{
    parameters:
        string localAddress;
        int localPort;
        string outputAddress;
        int outputPort;
        string destAddress;
        int destPort;
        int maxPayloadBytes @unit(B) = default(1449B);
        int egressIpv4Mtu @unit(B) = default(0B); // Minimum configured IPv4 path MTU. Zero leaves legacy downstream MTU handling in effect.
        int queueCapacity = default(16);
        int queueByteCapacity @unit(B) = default(32768B);
        double serviceInterval @unit(s) = default(0.1s);
        double maxRecordAge @unit(s) = default(-1s);
        int udpOldestFirstInterval = default(0); // Zero serves FIFO. K >= 2 selects the earliest deadline except on every Kth successful UDP submission.
        string availability = default(""); // Space-separated pairs of decimal times, e.g. "2s 5s 10s 12s".
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineObservationGateway);
        @lifecycleSupport;
        @display("i=block/app");
        @signal[packetReceived](type=inet::Packet);
        @signal[packetSent](type=inet::Packet);
        @signal[ingress](type=long);
        @signal[accepted](type=long);
        @signal[malformed](type=long);
        @signal[overflow](type=long);
        @signal[expiredOnArrival](type=long);
        @signal[expiredInQueue](type=long);
        @signal[discardedOnStop](type=long);
        @signal[discardedAfterStop](type=long);
        @signal[submitted](type=long);
        @signal[localDrop](type=long);
        @signal[admissionRefused](type=long);
        @signal[queueLength](type=long);
        @signal[queueWait](type=simtime_t);
        @statistic[queueLength](source=queueLength; record=vector; interpolationmode=sample-hold);
        @statistic[queueWait](source=queueWait; unit=s; record=histogram,vector; interpolationmode=none);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
