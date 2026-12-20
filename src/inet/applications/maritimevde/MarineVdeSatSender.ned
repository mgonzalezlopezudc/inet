// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends one allocated uplink request per admitted observation identity.
simple MarineVdeSatSender extends SimpleModule like IApp
{
    parameters:
        int destinationId; // Destination station identifier on the VDE service request.
        int maxPayloadBytes @unit(B) = default(194B); // Maximum application payload excluding the observation header.
        int maxTrackedRecords = default(16); // Capacity for tracking records submitted to the satellite service.
        double maximumAge @unit(s); // Age limit measured from the original creation time.
        double stopOperationTimeout @unit(s) = default(2s); // Maximum wait for a graceful application stop.
        @class(MarineVdeSatSender);
        @display("i=maritime/telemetry_source");
        @lifecycleSupport;
        @signal[packetSent](type=inet::Packet); // Packet submitted locally, before confirmation of delivery at the destination.
    gates:
        input socketIn; // Incoming satellite VDE data and service indications.
        output socketOut; // Data and control requests to the satellite VDE service.
        input localIn @directIn; // Direct handoff of a serialized observation from a colocated module.
}
