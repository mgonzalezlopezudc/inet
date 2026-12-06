//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.canapp;

import inet.applications.contract.IApp;

//
// Configurable CAN application supporting periodic/burst transmission,
// Remote-frame (RTR=1) auto-reply, sink reception, and ISO-TP targeting.
//
simple CanApp like IApp
{
    parameters:
        @class(CanApp);
        @display("i=block/app");
        string interfaceTableModule = default("^.interfaceTable");
        string clockModule = default(""); // relative path to an IClock module (optional)
        string interfaceName = default("can0");
        string frameFormat @enum("cbff","ceff","fbff","feff","xl") = default("cbff");
        int canId = default(0x100);
        bool rtr = default(false);
        bool brs = default(false);
        bool sec = default(false);
        int sdt = default(0);
        int vcid = default(0);
        int af = default(0);
        int payloadLength @unit(B) = default(8B);
        int fillByte = default(0xAA);
        string payloadPattern @enum("constant","alternating","worstCaseStuffing","counter","prbs") = default("constant");
        bool includeFreshnessCounter = default(false);
        int dlc = default(-1); // optional explicit DLC (-1 = derive from payloadLength)
        string trafficMode @enum("periodic","sporadic") = default("periodic");
        double startTime @unit(s) = default(-1s); // < 0 disables periodic sending (sink-only)
        double stopTime @unit(s) = default(-1s);
        volatile double sendInterval @unit(s) = default(10ms);
        volatile double releaseJitter @unit(s) = default(0s);
        double minInterArrivalTime @unit(s) = default(0s);
        double deadline @unit(s) = default(-1s); // relative deadline (< 0 disables deadline-miss check)
        double rtrReplyDelay @unit(s) = default(0s);
        int sendCount = default(0); // 0 = disabled, <0 = unlimited until stopTime
        bool receiveEnabled = default(true);
        bool autoReplyRtr = default(false);
        bool useIsoTp = default(false);
        int isotpRxCanId = default(0x7E8);
        bool isotpExtendedAddressing = default(false);
        int isotpTargetAddress = default(0);
        @signal[packetSent](type=inet::Packet);
        @signal[packetReceived](type=inet::Packet);
        @signal[canDeadlineMissed](type=simtime_t);
        @statistic[packetSent](title="packets sent"; record=count,"sum(packetBytes)"; interpolationmode=none);
        @statistic[packetReceived](title="packets received"; record=count,"sum(packetBytes)"; interpolationmode=none);
        @statistic[canDeadlineMissed](title="CAN deadline misses"; record=count,vector; interpolationmode=none);
    gates:
        input socketIn;
        output socketOut;
}
