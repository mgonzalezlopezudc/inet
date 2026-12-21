// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends received TER observation records to the independent UDP sink.
simple MarineVdeUdpEgress extends SimpleModule like IApp
{
    parameters:
        string outputAddress; // Local address bound to the outgoing UDP socket.
        int outputPort; // Local port of the outgoing UDP socket.
        string destAddress; // Address of the next UDP endpoint.
        int destPort; // UDP port of the next endpoint.
        @class(MarineVdeUdpEgress);
        @display("i=maritime/protocol_adapter");
        @signal[packetSent](type=inet::Packet); // Packet submitted locally, before confirmation of delivery at the destination.
    gates:
        input socketIn @labels(UdpCommand/up); // Incoming UDP data and service indications.
        output socketOut @labels(UdpCommand/down); // Data and control requests to the UDP service.
        input localIn @directIn; // Direct handoff of a serialized observation from a colocated module.
}
