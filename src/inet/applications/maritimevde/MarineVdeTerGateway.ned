// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Owns the sole observation FIFO for the stationary ship's TER service.
simple MarineVdeTerGateway extends SimpleModule like IApp
{
    parameters:
        int shoreStationId;
        int queueCapacity = default(16);
        int queueByteCapacity @unit(B) = default(3472B);
        double serviceInterval @unit(s) = default(0.1s);
        double maxRecordAge @unit(s) = default(-1s);
        string availability = default(""); // Space-separated pairs, e.g. "2s 5s 10s 12s".
        @class(MarineVdeTerGateway);
        @display("i=block/app");
        @signal[packetReceived](type=inet::Packet);
        @signal[packetSent](type=inet::Packet);
        @signal[ingress](type=long);
        @signal[malformed](type=long);
        @signal[expiredOnArrival](type=long);
        @signal[overflow](type=long);
        @signal[accepted](type=long);
        @signal[expiredInQueue](type=long);
        @signal[localDrop](type=long);
        @signal[submitted](type=long);
        @signal[completedSuccess](type=long);
        @signal[completedFailure](type=long);
        @signal[completionResult](type=long);
        @signal[queueLength](type=long);
        @signal[outstanding](type=long);
    gates:
        input socketIn;
        output socketOut;
        input localIn @directIn;
}
