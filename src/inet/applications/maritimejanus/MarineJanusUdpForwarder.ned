// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimejanus;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Submits local JANUS observations to the gateway UDP ingress without buffering.
simple MarineJanusUdpForwarder extends SimpleModule like IApp
{
    parameters:
        string localAddress;
        int localPort;
        string destAddress;
        int destPort;
        @class(::inet::maritimejanus::MarineJanusUdpForwarder);
        @display("i=block/app");
        @signal[localSubmitted](type=long);
        @signal[socketError](type=long);
        @statistic[localSubmitted](source=localSubmitted; record=sum);
        @statistic[socketError](source=socketError; record=sum);
    gates:
        input localIn @directIn;
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
