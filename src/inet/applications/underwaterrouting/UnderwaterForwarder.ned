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
        string dbrEstimateFrame = default(""); // Frame of the prepared local depth trace; empty selects static depth.
        xml dbrEstimateTrace = default(xml("<depthTrace/>")); // Prepared depth updates and withdrawals for a DBR relay.
        bool useLiveDepth = default(false); // Select typed live estimates instead of static or replay depth.
        string depthAdapterModule = default(""); // Same-node producer of live depth estimates.
        string algorithm @enum("flooding", "dbr", "vbf", "hhVbf") = default("flooding");
        int dbrRangeMm = default(150000);
        int dbrDeltaMm = default(30000);
        double dbrSoundSpeed @unit(mps) = default(1500mps);
        double vbfX @unit(m) = default(0m);
        double vbfY @unit(m) = default(0m);
        double vbfZ @unit(m) = default(0m);
        double vbfTargetX @unit(m) = default(0m);
        double vbfTargetY @unit(m) = default(0m);
        double vbfTargetZ @unit(m) = default(0m);
        int vbfPipeRadiusMm = default(10000);
        int vbfRangeMm = default(50000);
        double vbfSoundSpeed @unit(mps) = default(1500mps);
        double vbfDelayFactor @unit(s) = default(0.5s);
        double vbfThreshold = default(0.3);
        int hhVbfRedundancyRadiusMm = default(0);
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
        output observationOut @loose; // Unique, validated local sink delivery.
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

simple UnderwaterVbf extends UnderwaterForwarder
{
    parameters:
        algorithm = "vbf";
}

simple UnderwaterHhVbf extends UnderwaterForwarder
{
    parameters:
        algorithm = "hhVbf";
}
