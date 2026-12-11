//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.dtn;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Project-local one-bundle-per-datagram convergence layer for configured contacts.
simple BundleUdpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule;
        string localAddress = default("");
        int localPort;
        string peers = default(""); // Space-separated IPv4 address, port and path MTU triples.
        string routes = default(""); // Space-separated destination EID and zero-based peer index pairs.
        bool blindReplication = default(false); // Consider all configured outgoing peers for each remote bundle.
        string contacts = default(""); // Space-separated peer index, opening and closing decimal seconds triples.
        string pacingSeconds = default("1");
        int maxBundleBytes @unit(B) = default(65507B);
        @class(BundleUdpCla);
        @lifecycleSupport;
        @signal[bundleSubmitted](type=inet::Packet);
        @signal[bundleReceived](type=inet::Packet);
    gates:
        input socketIn;
        output socketOut;
        output bundleOut;
}
