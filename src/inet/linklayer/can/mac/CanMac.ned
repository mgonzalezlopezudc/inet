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
        bool oneShotMode = default(false);     // if true, do not automatically retransmit on arbitration loss or error
        @signal[packetSentToLower](type=inet::Packet);
        @signal[packetReceivedFromLower](type=inet::Packet);
        @signal[packetSentToUpper](type=inet::Packet);
        @signal[packetDropped](type=inet::Packet);
        @signal[canArbitrationLost](type=long);
        @signal[canErrorStateChanged](type=long);
        @signal[canTecChanged](type=long);
        @signal[canRecChanged](type=long);
        @statistic[packetSentToLower](title="CAN frames sent"; record=count,"sum(packetBytes)"; interpolationmode=none);
        @statistic[packetReceivedFromLower](title="CAN frames received"; record=count,"sum(packetBytes)"; interpolationmode=none);
        @statistic[canArbitrationLost](title="CAN arbitration losses"; record=count; interpolationmode=none);
        @statistic[canErrorState](title="CAN error state"; source=canErrorStateChanged; record=vector; interpolationmode=sample-hold);
        @statistic[canTec](title="CAN TEC"; source=canTecChanged; record=vector; interpolationmode=sample-hold);
        @statistic[canRec](title="CAN REC"; source=canRecChanged; record=vector; interpolationmode=sample-hold);
}
