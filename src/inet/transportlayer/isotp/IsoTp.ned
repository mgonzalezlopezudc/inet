//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.transportlayer.isotp;

import inet.common.SimpleModule;
import inet.transportlayer.isotp.contract.IIsoTp;

//
// ISO 15765-2:2024 (ISO-TP) transport layer providing segmentation, reassembly,
// Flow Control (CTS/WAIT/OVFLW, BS, STmin), N_As/N_Ar/N_Bs/N_Cr timers, and
// Normal/Extended addressing over Classical CAN and CAN FD (with optional
// maxPayloadLength override for experimental CAN XL).
//
simple IsoTp extends SimpleModule like IIsoTp
{
    parameters:
        @class(IsoTp);
        @display("i=block/transport");
        string interfaceTableModule;
        string interfaceName = default("can0");
        string frameFormat @enum("cbff","ceff","fbff","feff","xl") = default("cbff");
        bool brs = default(false);
        int txCanId = default(0x7E0);
        int rxCanId = default(0x7E8);
        int txDl @unit(B) = default(8B);          // 8B (CC), up to 64B (FD), or up to 2048B (XL override)
        bool extendedAddressing = default(false);
        int targetAddress = default(0);           // N_TA when extendedAddressing == true
        bool paddingEnabled = default(true);
        int paddingByte = default(0xCC);
        int blockSize = default(0);               // FC BS (0 = unlimited)
        int stMin = default(0);                   // FC STmin (0x00..0x7F ms; 0xF1..0xF9 = 100..900 us)
        int nWftMax = default(3);                 // max consecutive FC(WAIT) before N_WFT_OVRN
        int rxMaxBufferSize @unit(B) = default(65535B); // triggers FC(OVFLW) if FF_DL exceeds this
        int rxFcWaitCount = default(0);           // optional: send N FC(WAIT) before FC(CTS)
        double rxFcWaitInterval @unit(s) = default(2ms);
        double nBsTimeout @unit(s) = default(1s);
        double nCrTimeout @unit(s) = default(1s);
        @signal[packetReceivedFromUpper](type=inet::Packet);
        @signal[packetReceivedFromUpper](type=inet::Packet);
        @signal[packetReceivedFromUpper](type=inet::Packet);
        @signal[packetSentToLower](type=inet::Packet);
        @signal[packetReceivedFromLower](type=inet::Packet);
        @signal[packetSentToUpper](type=inet::Packet);
        @signal[packetDropped](type=inet::Packet);
        @signal[isotpError](type=long);
        @statistic[packetSentToLower](title="ISO-TP frames sent"; record=count; interpolationmode=none);
        @statistic[packetSentToUpper](title="ISO-TP SDUs received"; record=count,"sum(packetBytes)"; interpolationmode=none);
        @statistic[isotpError](title="ISO-TP errors"; record=count,vector; interpolationmode=none);
    gates:
        input upperLayerIn;
        output upperLayerOut;
        input lowerLayerIn;
        output lowerLayerOut;
}
