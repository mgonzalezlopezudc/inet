// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.dtn.tcpcl;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Configured TCPCLv4 peer. An active session sends retained bundles in sequence.
simple BundleTcpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule; // Path to the local bundle protocol agent holding the records to forward.
        string peerNodeId; // Expected node identifier of the remote TCPCL endpoint.
        bool active = default(false); // Initiate the connection when true, otherwise listen for a peer.
        string peerAddress = default(""); // Required in the active role.
        int port = default(4556); // TCP port used for the convergence layer session.
        bool requireTls = default(false); // Both peers must negotiate TLS when enabled.
        bool allowBundleFragments = default(false); // Allow one BPv7 fragment per transfer when the agent supports fragments.
        string tlsCaFile = default(""); // Trust anchor file for the simulated TLS session.
        string tlsCertificateFile = default(""); // Local certificate file used when TLS is required.
        string tlsKeyFile = default(""); // Local private key file for the simulated TLS endpoint.
        double connectDelay @unit(s) = default(1s); // Relative to application startup.
        double sessionTimeout @unit(s) = default(10s); // Bounds negotiation and transfer.
        int keepaliveInterval = default(0); // Preferred TCPCL keepalive in whole seconds. Zero disables it.
        int maxOutboundTransfers = default(1); // Per active session, including refused transfers.
        int segmentMru @unit(B) = default(4096B); // Maximum number of bytes accepted in one incoming transfer segment.
        int transferMru @unit(B) = default(65507B); // Maximum bytes accepted across a complete incoming transfer.
        int readSize @unit(B) = default(4096B); // Requested TCP read size in bytes. A read may contain part of a protocol message.
        @class(BundleTcpCla);
        @display("i=maritime/dtn_cla");
        @lifecycleSupport;
    gates:
        input socketIn; // Incoming TCP data and service indications.
        output socketOut; // Data and control requests to the TCP service.
}
