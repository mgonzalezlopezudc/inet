// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.dtn.tcpcl;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Configured TCPCLv4 peer. An active session sends retained bundles in sequence.
simple BundleTcpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule;
        string peerNodeId;
        bool active = default(false);
        string peerAddress = default(""); // Required in the active role.
        int port = default(4556);
        bool requireTls = default(false); // Both peers must negotiate TLS when enabled.
        bool allowBundleFragments = default(false); // Allow one BPv7 fragment per transfer when the agent supports fragments.
        string tlsCaFile = default("");
        string tlsCertificateFile = default("");
        string tlsKeyFile = default("");
        double connectDelay @unit(s) = default(1s); // Relative to application startup.
        double sessionTimeout @unit(s) = default(10s); // Bounds negotiation and transfer.
        int keepaliveInterval = default(0); // Preferred TCPCL keepalive in whole seconds. Zero disables it.
        int maxOutboundTransfers = default(1); // Per active session, including refused transfers.
        int segmentMru @unit(B) = default(4096B);
        int transferMru @unit(B) = default(65507B);
        int readSize @unit(B) = default(4096B);
        @class(BundleTcpCla);
        @lifecycleSupport;
    gates:
        input socketIn;
        output socketOut;
}
