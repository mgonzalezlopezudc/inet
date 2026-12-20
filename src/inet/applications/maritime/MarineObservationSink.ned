// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Counts unique observations and duplicate arrivals by source and sequence. A batch has
// one outer record identity and several sample identities. Item age is measured from the
// individual sample time.
//
simple MarineObservationSink extends SimpleModule like IApp
{
    parameters:
        string localAddress = default(""); // Local address for the UDP socket.
        int localPort; // Local UDP port to bind.
        bool acknowledgeObservations = default(false); // Return a 21-byte UDP acknowledgment to the sender of each valid, nonconflicting record.
        int maxPayloadBytes @unit(B) = default(1449B); // Maximum application payload excluding the observation header.
        bool numericPayload = default(false); // Validate numeric readings on this configured application port.
        int maxBatchItems = default(0); // A positive value selects the separate batch format on this port.
        int maxOuterRecords = default(1024); // Limit on tracked outer observation identities for batch processing.
        int maxBatchItemHistory = default(1024); // Maximum sample identities retained for detecting repeated batch items.
        double maxItemAge @unit(s) = default(30s); // Age limit measured from each sample's own generation time.
        double stopOperationTimeout @unit(s) = default(2s); // Maximum wait for a graceful application stop.
        @class(MarineObservationSink);
        @lifecycleSupport;
        @display("i=maritime/telemetry_sink");
        @signal[packetReceived](type=inet::Packet); // Packet observed at the receiving application or gateway.
        @signal[unique](type=long); // First accepted arrivals of distinct observation identities.
        @signal[duplicates](type=long); // Repeated copies of an observation already counted at this sink.
        @signal[conflicts](type=long); // Reuse of an observation identity with different contents.
        @signal[malformed](type=long); // Records rejected because the header, payload or timestamp failed validation.
        @signal[uniquePayloadBytes](type=long); // Payload bytes contributed by a newly accepted identity, excluding the observation header.
        @signal[observationDelay](type=simtime_t); // Elapsed simulation time since the record's original creation.
        @signal[batchItemReceived](type=inet::Packet); // Individual sample recovered from a batch at the sink.
        @signal[observationConfirmed](type=inet::Packet); // Valid first record or byte-identical repeat for a local receipt sender.
        @statistic[uniquePayloadBytes](source=uniquePayloadBytes; unit=B; record=sum,vector); // Payload bytes contributed by a newly accepted identity, excluding the observation header.
        @statistic[observationDelay](source=observationDelay; unit=s; record=histogram,vector; interpolationmode=none); // Elapsed simulation time since the record's original creation.
    gates:
        input socketIn @labels(UdpCommand/up); // Incoming UDP data and service indications.
        output socketOut @labels(UdpCommand/down); // Data and control requests to the UDP service.
}
