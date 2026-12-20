// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Return a compact receipt over UDP for each nonconflicting observation
// accepted by the selected sinks on this host. The return link can be
// unavailable independently of the forward bearer.
simple MarineReceiptSender extends SimpleModule like IApp
{
    parameters:
        string sinkModules; // Space-separated paths to local observation sinks.
        string localAddress; // Local IPv4 address on the return path.
        int localPort;
        string destAddress; // IPv4 address of the gateway output socket.
        int destPort;
        string availability = default(""); // Opening and closing time pairs. Empty permits continuous service.
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineReceiptSender);
        @lifecycleSupport;
        @display("i=maritime/telemetry_source");
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}
