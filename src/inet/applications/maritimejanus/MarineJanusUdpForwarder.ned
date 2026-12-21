// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimejanus;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Submits local JANUS observations to the gateway UDP ingress without buffering.
simple MarineJanusUdpForwarder extends SimpleModule like IApp
{
    parameters:
        string localAddress; // Local address for the UDP socket.
        int localPort; // Local UDP port to bind.
        string destAddress; // Address of the next UDP endpoint.
        int destPort; // UDP port of the next endpoint.
        @class(::inet::maritimejanus::MarineJanusUdpForwarder);
        @display("i=maritime/protocol_adapter");
        @signal[localSubmitted](type=long); // Local observations passed to UDP for delivery to the gateway.
        @signal[socketError](type=long); // Error indication returned by the UDP socket.
        @statistic[localSubmitted](source=localSubmitted; record=sum); // Local observations passed to UDP for delivery to the gateway.
        @statistic[socketError](source=socketError; record=sum); // Error indication returned by the UDP socket.
    gates:
        input localIn @directIn; // Direct handoff of a serialized observation from a colocated module.
        input socketIn @labels(UdpCommand/up); // Incoming UDP data and service indications.
        output socketOut @labels(UdpCommand/down); // Data and control requests to the UDP service.
}
