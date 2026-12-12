// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.dtn.tcpcl;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Configured cleartext TCPCLv4 peer. An active session sends one retained whole bundle.
simple BundleTcpCla extends SimpleModule like IApp
{
    parameters:
        string agentModule;
        string peerNodeId;
        bool active = default(false);
        string peerAddress = default(""); // Required in the active role.
        int port = default(4556);
        double connectDelay @unit(s) = default(1s); // Relative to application startup.
        double sessionTimeout @unit(s) = default(10s); // Bounds negotiation and transfer.
        int segmentMru @unit(B) = default(4096B);
        int transferMru @unit(B) = default(65507B);
        int readSize @unit(B) = default(4096B);
        @class(BundleTcpCla);
        @lifecycleSupport;
    gates:
        input socketIn;
        output socketOut;
}
