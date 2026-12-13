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
        int sprayCopies = default(0); // Positive enables the private credit service on this port.
        string sprayPeerNodes = default(""); // BP node EIDs in configured peer order.
        int sprayLedgerCapacity = default(64); // Each of the outgoing and incoming ledgers.
        int sprayAttempts = default(2); // Total submissions per offer, paced like other data.
        string contacts = default(""); // Space-separated peer index, opening and closing decimal seconds triples.
        bool scheduledRouting = default(false); // Use the static contact-plan research routing profile.
        int contactPlanVersion = default(1);
        string contactPlanFile = default("");
        string scheduledPeerNodes = default(""); // Canonical node IDs in peer order.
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
