//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can.mac;

import inet.linklayer.base.MacProtocolBase;
import inet.linklayer.can.contract.ICanMac;

//
// CAN MAC controller implementing ISO 11898-1:2024 CSMA/CR arbitration retry,
// hardware acceptance filtering, and error confinement.
//
simple CanMac extends MacProtocolBase like ICanMac
{
    parameters:
        @class(CanMac);
        double bitrate @unit(bps) = default(500kbps);
        string acceptanceFilter = default(""); // comma-separated "id/mask" (or "id/mask@vcid/mask:af/mask" for XL); empty = accept all
        bool oneShotMode = default(false);     // equivalent to retransmissionLimit=0
        int retransmissionLimit = default(-1); // -1 permits unlimited retries after transmission errors
        bool reselectOnRetry = default(true);  // if true, re-evaluate txQueue head on retry after arbitration loss
        string loopbackMode @enum("none","internal","external") = default("none");
        string controllerCapability @enum("canClassic","canFdTolerant","canFd","canXl") = default("canXl");
        bool listenOnlyMode = default(false);  // if true, monitor bus without transmitting, ACKing, or emitting active error flags
        bool restrictedOperation = default(false); // receive and ACK, with error and overload signalling inhibited
        bool errorSignalling = default(true); // when disabled, operate only in XL frame format
        bool protocolExceptionHandling = default(true); // enter re-integration for recessive FD res or XL resXL
        bool automaticBusOffRestart = default(true); // request re-integration immediately upon entering bus-off
        int rxBufferCapacity = default(0);     // bounded RX FIFO capacity (0 = unlimited / immediate sendUp)
        double rxDrainInterval @unit(s) = default(0s); // host read delay per buffered RX frame
        string rxOverflowPolicy @enum("dropNewest","overwriteOldest") = default("dropNewest");
        @signal[packetSentToLower](type=inet::Packet);
        @signal[packetReceivedFromLower](type=inet::Packet);
        @signal[packetSentToUpper](type=inet::Packet);
        @signal[packetDropped](type=inet::Packet);
        @signal[canFrameDropped](type=inet::Packet);
        @signal[canTxAborted](type=inet::Packet);
        @signal[canRxBufferOverflow](type=inet::Packet);
        @signal[canArbitrationLost](type=long);
        @signal[canArbitrationAttempt](type=long);
        @signal[canArbitrationWon](type=long);
        @signal[canTxDelay](type=simtime_t);
        @signal[canRetransmissions](type=long);
        @signal[canPayloadBytesSent](type=long);
        @signal[canErrorStateChanged](type=long);
        @signal[canTecChanged](type=long);
        @signal[canRecChanged](type=long);
        @statistic[packetSentToLower](title="CAN frames sent"; record=count,"sum(packetBytes)"; interpolationmode=none);
        @statistic[packetReceivedFromLower](title="CAN frames received"; record=count,"sum(packetBytes)"; interpolationmode=none);
        @statistic[canFrameDropped](title="CAN frames dropped"; record=count; interpolationmode=none);
        @statistic[canTxAborted](title="CAN TX aborts"; record=count; interpolationmode=none);
        @statistic[canRxBufferOverflow](title="CAN RX buffer overflows"; record=count; interpolationmode=none);
        @statistic[canArbitrationLost](title="CAN arbitration losses"; record=count; interpolationmode=none);
        @statistic[canArbitrationAttempt](title="CAN arbitration attempts"; record=count; interpolationmode=none);
        @statistic[canArbitrationWon](title="CAN arbitration wins"; record=count; interpolationmode=none);
        @statistic[canTxDelay](title="CAN TX delay"; record=mean,max,histogram,vector; unit=s; interpolationmode=none);
        @statistic[canRetransmissions](title="CAN retransmissions"; record=count; interpolationmode=none);
        @statistic[canPayloadBytesSent](title="CAN effective payload bytes sent"; record=sum; unit=B; interpolationmode=none);
        @statistic[canErrorState](title="CAN error state"; source=canErrorStateChanged; record=vector; interpolationmode=sample-hold);
        @statistic[canTec](title="CAN TEC"; source=canTecChanged; record=vector; interpolationmode=sample-hold);
        @statistic[canRec](title="CAN REC"; source=canRecChanged; record=vector; interpolationmode=sample-hold);
}
