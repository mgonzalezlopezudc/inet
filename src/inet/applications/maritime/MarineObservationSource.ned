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
        string opticalInterface = default(""); // Set with acousticInterface to enable local bearer selection.
        string acousticInterface = default(""); // Uses localAddress and destAddress.
        string opticalDestAddress = default("");
        string opticalAvailability = default(""); // Sorted pairs of exact times, for example "2s 4s".
        int sourceId;
        string payload = default("");
        int maxPayloadBytes @unit(B) = default(1449B);
        int recordCount = default(1);
        double startTime @unit(s) = default(1s); // Used for periodic observations.
        double sendInterval @unit(s) = default(1s); // Used for periodic observations.
        string sampleTrace = default(""); // Optional CSV with absolute timeNs and valueC.
        int maxSampleRows = default(100000);
        double changeThreshold = default(1); // Absolute Celsius change since the last generated record.
        double maxSilence @unit(s) = default(-1s); // Evaluated only at sample ticks. Negative disables it.
        bool reportEverySample = default(false);
        int maxBatchItems = default(0); // Zero emits individual observations.
        string maxBatchWait = default("1s"); // Exact decimal duration, used only for batching.
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineObservationSource);
        @lifecycleSupport;
        @display("i=block/source");
        @signal[packetSent](type=inet::Packet);
        @signal[observationRefused](type=inet::Packet);
        @signal[generated](type=long);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
