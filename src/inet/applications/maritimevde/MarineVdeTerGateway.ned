// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Owns the sole observation FIFO for the stationary ship's TER service.
simple MarineVdeTerGateway extends SimpleModule like IApp
{
    parameters:
        int shoreStationId; // Address of the shore station receiving terrestrial VDE requests.
        int queueCapacity = default(16); // Maximum number of records waiting for service.
        int queueByteCapacity @unit(B) = default(3472B); // Maximum total serialized size of queued records, including headers.
        double serviceInterval @unit(s) = default(0.1s); // Minimum spacing between successive queue submissions.
        double maxRecordAge @unit(s) = default(-1s); // Age limit measured from the original record creation time.
        string availability = default(""); // Space-separated pairs, e.g. "2s 5s 10s 12s".
        @class(MarineVdeTerGateway);
        @display("i=maritime/multi_bearer_gateway");
        @signal[packetReceived](type=inet::Packet); // Packet observed at the receiving application or gateway.
        @signal[packetSent](type=inet::Packet); // Packet submitted locally, before confirmation of delivery at the destination.
        @signal[ingress](type=long); // Records presented to the gateway before validation and admission.
        @signal[malformed](type=long); // Records rejected because the header, payload or timestamp failed validation.
        @signal[expiredOnArrival](type=long); // Records already past their lifetime when presented for admission.
        @signal[overflow](type=long); // Records refused because the queue's record or byte limit would be exceeded.
        @signal[accepted](type=long); // Records admitted to the forwarding queue.
        @signal[expiredInQueue](type=long); // Records whose lifetime ended while waiting for service.
        @signal[localDrop](type=long); // Records lost locally at submission.
        @signal[submitted](type=long); // Records handed to the outgoing service. The remote sink may still receive fewer records.
        @signal[completedSuccess](type=long); // Successful short data service completions at the gateway.
        @signal[completedFailure](type=long); // Failed short data service completions at the gateway.
        @signal[completionResult](type=long); // VDE result code for the completed request.
        @signal[queueLength](type=long); // Number of records waiting for service after a queue change.
        @signal[outstanding](type=long); // One while a request awaits completion and zero after its result arrives.
    gates:
        input socketIn; // Incoming terrestrial VDE data and service indications.
        output socketOut; // Data and control requests to the terrestrial VDE service.
        input localIn @directIn; // Direct handoff of a serialized observation from a colocated module.
}
