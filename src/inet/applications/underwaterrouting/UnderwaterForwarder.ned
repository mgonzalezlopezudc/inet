// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwaterrouting;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Forwards a private UDP observation record by one-hop acoustic broadcast.
simple UnderwaterForwarder extends SimpleModule like IApp
{
    parameters:
        string interfaceTableModule = default("^.interfaceTable");
        string acousticInterface = default("wlan0");
        int port = default(5555);
        int originId;
        double depth @unit(m) = default(0m);
        string algorithm @enum("flooding", "dbr") = default("flooding");
        int dbrRangeMm = default(150000);
        int dbrDeltaMm = default(30000);
        double dbrSoundSpeed @unit(mps) = default(1500mps);
        bool relay = default(false);
        bool sink = default(false);
        int initialHopBudget = default(0);
        string payload = default("");
        int recordCount = default(0);
        double startTime @unit(s) = default(1s);
        double sendInterval @unit(s) = default(5s);
        double maxAge @unit(s) = default(30s);
        int jitterNs = default(0);
        int jitterRng = default(0);
        int maxPayloadBytes @unit(B) = default(204B);
        int pendingCapacity = default(128);
        int historyCapacity = default(1024);
        int sinkCapacity = default(1024);
        double stopOperationTimeout @unit(s) = default(2s);
        @class(UnderwaterForwarder);
        @lifecycleSupport;
        @signal[packetSent](type=inet::Packet);
        @signal[packetReceived](type=inet::Packet);
    gates:
        input socketIn @labels(UdpCommand/up);
        output socketOut @labels(UdpCommand/down);
}

simple UnderwaterFlooding extends UnderwaterForwarder
{
    parameters:
        algorithm = "flooding";
}

simple UnderwaterDbr extends UnderwaterForwarder
{
    parameters:
        algorithm = "dbr";
}
