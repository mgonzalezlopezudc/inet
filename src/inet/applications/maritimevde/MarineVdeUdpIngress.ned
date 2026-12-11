// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Transfers each received datagram to the collocated stationary TER gateway.
simple MarineVdeUdpIngress extends SimpleModule like IApp
{
    parameters:
        string localAddress;
        int localPort;
        string terGatewayModule;
        @class(MarineVdeUdpIngress);
        @display("i=block/app");
        @signal[packetReceived](type=inet::Packet);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
