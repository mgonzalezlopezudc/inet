// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends received TER observation records to the independent UDP sink.
simple MarineVdeUdpEgress extends SimpleModule like IApp
{
    parameters:
        string outputAddress;
        int outputPort;
        string destAddress;
        int destPort;
        @class(MarineVdeUdpEgress);
        @display("i=block/app");
        @signal[packetSent](type=inet::Packet);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
        input localIn @directIn;
}
