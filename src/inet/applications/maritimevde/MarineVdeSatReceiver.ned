// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Validates the allocated segment and forwards it over a modeled ground feed.
simple MarineVdeSatReceiver extends SimpleModule like IApp
{
    parameters:
        int vesselId; // Expected sending vessel identifier.
        int destinationId; // Expected destination identifier in the received satellite segment.
        int maxPayloadBytes @unit(B) = default(194B); // Maximum application payload excluding the observation header.
        double maximumAge @unit(s); // Age limit measured from the original creation time.
        double stopOperationTimeout @unit(s) = default(2s); // Maximum wait for a graceful application stop.
        @class(MarineVdeSatReceiver);
        @display("i=maritime/telemetry_sink");
        @lifecycleSupport;
        @signal[packetReceived](type=inet::Packet); // Packet observed at the receiving application or gateway.
    gates:
        input socketIn; // Incoming satellite VDE data and service indications.
        output socketOut; // Data and control requests to the satellite VDE service.
        output groundOut; // Forward validated observations over the modeled ground connection.
}
