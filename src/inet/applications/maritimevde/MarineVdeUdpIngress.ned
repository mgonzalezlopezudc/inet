// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Transfers each received datagram to the collocated stationary TER gateway.
simple MarineVdeUdpIngress extends SimpleModule like IApp
{
    parameters:
        string localAddress; // Local address for the UDP socket.
        int localPort; // Local UDP port to bind.
        string terGatewayModule; // Path to the local terrestrial gateway accepting UDP ingress records.
        @class(MarineVdeUdpIngress);
        @display("i=maritime/protocol_adapter");
        @signal[packetReceived](type=inet::Packet); // Packet observed at the receiving application or gateway.
    gates:
        input socketIn @labels(UdpCommand/up); // Incoming UDP data and service indications.
        output socketOut @labels(UdpCommand/down); // Data and control requests to the UDP service.
}
