// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Receives acknowledged short data from the configured ship.
simple MarineVdeTerReceiver extends SimpleModule like IApp
{
    parameters:
        int shipStationId; // Accept terrestrial data from this ship identifier.
        string udpEgressModule; // Path to the local module that forwards the received record over UDP.
        @class(MarineVdeTerReceiver);
        @display("i=maritime/telemetry_sink");
        @signal[packetReceived](type=inet::Packet); // Packet observed at the receiving application or gateway.
        @signal[malformed](type=long); // Records rejected because the header, payload or timestamp failed validation.
    gates:
        input socketIn; // Incoming terrestrial VDE data and service indications.
        output socketOut; // Data and control requests to the terrestrial VDE service.
}
