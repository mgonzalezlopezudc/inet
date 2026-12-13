//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.canapp;

import inet.applications.contract.IApp;

//
// Configurable CAN and ISO-TP traffic generator and sink application supporting
// periodic and sporadic frames, Remote Transmission Request (RTR) auto-replies,
// and end-to-end deadline monitoring.
//
// Generates Classical CAN (`cbff`, `ceff`), CAN FD (`fbff`, `feff`), or CAN XL
// (`xl`) frames directly over ~CanMac (`useIsoTp = false`), or sends and receives
// segmented SDUs through ~IsoTp (`useIsoTp = true`). Supports multiple payload
// patterns (`constant`, `alternating`, `worstCaseStuffing`, `counter`, `prbs`),
// optional trailing freshness counters, explicit DLC overrides, and latency
// deadline checks against `CreationTimeTag`. When `autoReplyRtr` is enabled,
// incoming Classical CAN RTR frames matching `canId` trigger an automatic data
// frame response after `rtrReplyDelay`.
//
// @see ~CanNode, ~CanMac, ~IsoTp, ~CanReq, ~CanInd, ~IsoTpReq, ~IsoTpInd
//
simple CanApp like IApp
{
    parameters:
        @class(CanApp);
        @display("i=block/app");
        string interfaceTableModule = default("^.interfaceTable"); // path to the InterfaceTable module used to resolve interfaceName
        string clockModule = default(""); // relative path to an optional IClock module (empty uses simulation time)
        string interfaceName = default("can0"); // target CAN interface name in InterfaceTable (empty uses default routing)
        string frameFormat @enum("cbff","ceff","fbff","feff","xl") = default("cbff"); // CAN frame format for outgoing frames (cbff, ceff, fbff, feff, or xl)
        int canId = default(0x100); // CAN identifier for outgoing frames (11-bit base/priority or 29-bit extended) and RTR matching
        bool rtr = default(false); // set Remote Transmission Request flag on outgoing Classical CAN frames
        bool brs = default(false); // enable Bit Rate Switch for CAN FD frames (fbff/feff)
        bool sec = default(false); // enable Simple Extended Content flag for CAN XL frames
        int sdt = default(0); // CAN XL Service Data Unit Type field (CiA 611-1, 8-bit)
        int vcid = default(0); // CAN XL Virtual CAN Network ID (8-bit)
        int af = default(0); // CAN XL Acceptance Field (32-bit)
        int payloadLength @unit(B) = default(8B); // payload length of generated frames or ISO-TP SDUs
        int fillByte = default(0xAA); // fill byte repeated when payloadPattern is "constant"
        string payloadPattern @enum("constant","alternating","worstCaseStuffing","counter","prbs") = default("constant"); // payload byte pattern (constant, alternating, worstCaseStuffing, counter, or prbs)
        bool includeFreshnessCounter = default(false); // embed a sequence counter in the trailing payload bytes (2 B, or 1 B when payloadLength is 1 B)
        int dlc = default(-1); // optional explicit DLC override (-1 derives DLC from payloadLength)
        string trafficMode @enum("periodic","sporadic") = default("periodic"); // transmission scheduling mode ("periodic" or "sporadic")
        double startTime @unit(s) = default(-1s); // time to transmit the first frame (< 0 disables sending for sink-only operation)
        double stopTime @unit(s) = default(-1s); // time after which no further frames are scheduled (< 0 sends indefinitely)
        volatile double sendInterval @unit(s) = default(10ms); // base send period ("periodic") or random delay after minInterArrivalTime ("sporadic")
        volatile double releaseJitter @unit(s) = default(0s); // per-frame release jitter added to the periodic transmission schedule
        double minInterArrivalTime @unit(s) = default(0s); // minimum spacing between consecutive transmissions in "sporadic" mode
        double deadline @unit(s) = default(-1s); // relative end-to-end latency deadline for received packets (< 0 disables deadline checking)
        double rtrReplyDelay @unit(s) = default(0s); // delay before transmitting an automatic reply to a matching RTR frame
        int sendCount = default(0); // maximum number of frames to send (0 disables sending, < 0 sends without count limit until stopTime)
        bool receiveEnabled = default(true); // register the active protocol ("can" or "isotp") on socketIn to receive packets
        bool autoReplyRtr = default(false); // automatically respond to incoming Classical CAN RTR frames matching canId
        bool useIsoTp = default(false); // send and receive via IsoTp instead of raw CAN frames
        int isotpRxCanId = default(0x7E8); // expected peer CAN ID for ISO-TP Flow Control and response frames when useIsoTp is true
        bool isotpExtendedAddressing = default(false); // enable ISO 15765-2 extended addressing (1-byte N_TA prefix)
        int isotpTargetAddress = default(0); // ISO-TP target address (N_TA) byte when isotpExtendedAddressing is true
        @signal[packetSent](type=inet::Packet); // emitted with each transmitted packet
        @signal[packetReceived](type=inet::Packet); // emitted with each received packet
        @signal[canDeadlineMissed](type=simtime_t); // emitted with observed latency when a received packet exceeds deadline
        @statistic[packetSent](title="packets sent"; record=count,"sum(packetBytes)"; interpolationmode=none); // number and total bytes of sent packets
        @statistic[packetReceived](title="packets received"; record=count,"sum(packetBytes)"; interpolationmode=none); // number and total bytes of received packets
        @statistic[canDeadlineMissed](title="CAN deadline misses"; record=count,vector; interpolationmode=none); // count and vector of end-to-end deadline misses
    gates:
        input socketIn; // input gate receiving CAN or ISO-TP packets from lower layers
        output socketOut; // output gate sending CAN or ISO-TP packets to lower layers
}
