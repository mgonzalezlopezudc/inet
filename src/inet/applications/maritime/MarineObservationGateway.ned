// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Queues validated UDP observations for paced forwarding. Availability is a sequence of
// nonoverlapping start and end times. Service can start at the opening instant but must
// precede closing. Records can expire while the queue waits for the next window.
//
simple MarineObservationGateway extends SimpleModule like IApp
{
    parameters:
        string localAddress; // Local address for the UDP socket.
        int localPort; // Local UDP port to bind.
        string outputAddress; // Local address bound to the outgoing UDP socket.
        int outputPort; // Local port of the outgoing UDP socket.
        string destAddress; // Address of the next UDP endpoint.
        int destPort; // UDP port of the next endpoint.
        int maxPayloadBytes @unit(B) = default(1449B); // Maximum application payload excluding the observation header.
        int egressIpv4Mtu @unit(B) = default(0B); // Minimum configured IPv4 path MTU. Zero leaves legacy downstream MTU handling in effect.
        int queueCapacity = default(16); // Maximum number of records waiting for service.
        int queueByteCapacity @unit(B) = default(32768B); // Maximum total serialized size of queued records, including headers.
        double serviceInterval @unit(s) = default(0.1s); // Minimum spacing between successive queue submissions.
        double maxRecordAge @unit(s) = default(-1s); // Age from creation at which a record expires. Use -1s to disable expiry.
        int udpOldestFirstInterval = default(0); // Zero serves FIFO. K >= 2 selects the earliest deadline except on every Kth successful UDP submission.
        string availability = default(""); // Space-separated pairs of decimal times, e.g. "2s 5s 10s 12s".
        double stopOperationTimeout @unit(s) = default(2s); // Maximum wait for a graceful application stop.
        @class(MarineObservationGateway);
        @lifecycleSupport;
        @display("i=maritime/multi_bearer_gateway");
        @signal[packetReceived](type=inet::Packet); // Packet observed at the receiving application or gateway.
        @signal[packetSent](type=inet::Packet); // Packet submitted locally, before confirmation of delivery at the destination.
        @signal[ingress](type=long); // Records presented to the gateway before validation and admission.
        @signal[accepted](type=long); // Records admitted to the forwarding queue.
        @signal[malformed](type=long); // Records rejected because the header, payload or timestamp failed validation.
        @signal[overflow](type=long); // Records refused because the queue's record or byte limit would be exceeded.
        @signal[expiredOnArrival](type=long); // Records already past their lifetime when presented for admission.
        @signal[expiredInQueue](type=long); // Records whose lifetime ended while waiting for service.
        @signal[discardedOnStop](type=long); // Queued records removed during application shutdown.
        @signal[discardedAfterStop](type=long); // Arrivals discarded after admission has stopped.
        @signal[submitted](type=long); // Records handed to the outgoing service. The remote sink may still receive fewer records.
        @signal[localDrop](type=long); // Records lost locally at submission.
        @signal[admissionRefused](type=long); // Records that cannot fit an eligible outgoing transport.
        @signal[queueLength](type=long); // Number of records waiting for service after a queue change.
        @signal[queueWait](type=simtime_t); // Time between admission and removal for submission.
        @statistic[queueLength](source=queueLength; record=vector; interpolationmode=sample-hold); // Number of records waiting for service after a queue change.
        @statistic[queueWait](source=queueWait; unit=s; record=histogram,vector; interpolationmode=none); // Time between admission and removal for submission.
    gates:
        input socketIn @labels(UdpCommand/up); // Incoming UDP data and service indications.
        output socketOut @labels(UdpCommand/down); // Data and control requests to the UDP service.
}
