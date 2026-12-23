//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.transportlayer.isotp;

import inet.common.SimpleModule;
import inet.transportlayer.isotp.contract.IIsoTp;

//
// ISO 15765-2:2024 (ISO-TP) transport protocol module providing segmentation,
// reassembly, and Flow Control over CAN, CAN FD, and experimental CAN XL.
//
// Segments upper-layer SDUs exceeding a single CAN frame (`txDl`) into First
// Frame (FF) and Consecutive Frame (CF) sequences governed by receiver Flow
// Control (FC) frames (`CTS`, `WAIT`, `OVFLW`, `BS`, `STmin`), enforcing
// `N_Bs` and `N_Cr` protocol timeouts and `nWftMax` wait limits. Supports
// Classical CAN (8 B), CAN FD (up to 64 B with SF/FF escape lengths and optional
// `brs`), experimental CAN XL (`txDl` up to 2048 B), Normal and Extended
// addressing (`extendedAddressing`, `targetAddress`), and DLC padding.
// Non-ISO-TP CAN packets carrying ~CanReq or ~CanInd pass through
// transparently between upper and lower layers.
//
// @see ~IIsoTp, ~IsoTpHeader, ~IsoTpReq, ~IsoTpInd, ~IsoTpErrorInd, ~IsoTpResult, ~CanNode, ~CanApp
//
simple IsoTp extends SimpleModule like IIsoTp
{
    parameters:
        @class(IsoTp);
        @display("i=block/transport");
        string interfaceTableModule; // path to the host node's InterfaceTable module
        string interfaceName = default("can0"); // target CAN interface name in InterfaceTable (empty omits interface pinning)
        string frameFormat @enum("cbff","ceff","fbff","feff","xl") = default("cbff"); // CAN frame format used for outgoing ISO-TP PDUs (cbff, ceff, fbff, feff, or xl)
        bool brs = default(false); // enable CAN FD Bit Rate Switch on outgoing ISO-TP PDUs
        int txCanId = default(0x7E0); // default CAN ID for outgoing ISO-TP frames when not overridden by IsoTpReq
        int rxCanId = default(0x7E8); // default CAN ID monitored for incoming ISO-TP frames and Flow Control replies
        int txDl @unit(B) = default(8B); // maximum CAN payload length (TX_DL): 8 B for Classical CAN, up to 64 B for CAN FD, or up to 2048 B for CAN XL
        bool extendedAddressing = default(false); // enable ISO 15765-2 extended addressing (1-byte N_TA prefix before N_PCI)
        int targetAddress = default(0); // default Network Target Address (N_TA) byte when extendedAddressing is true
        bool paddingEnabled = default(true); // pad short ISO-TP CAN frames to valid Classical CAN (8 B) or CAN FD DLC sizes
        int paddingByte = default(0xCC); // byte value written into padding bytes when paddingEnabled is true
        int blockSize = default(0); // advertised Flow Control Block Size (BS); 0 requests unlimited CFs per block
        int stMin = default(0); // advertised Flow Control Separation Time Minimum (STmin: 0x00..0x7F ms, or 0xF1..0xF9 for 100..900 us)
        int nWftMax = default(3); // maximum consecutive Flow Control Wait frames tolerated before reporting ISOTP_N_WFT_OVRN
        int rxMaxBufferSize @unit(B) = default(65535B); // maximum incoming reassembly buffer size; triggers FC(OVFLW) if FF_DL exceeds this limit
        int rxFcWaitCount = default(0); // number of FC(WAIT) frames emitted before FC(CTS) on incoming FF
        double rxFcWaitInterval @unit(s) = default(2ms); // interval between consecutive receiver-generated FC(WAIT) frames
        double nAsTimeout @unit(s) = default(1s); // local transmit confirmation guard for segmented data
        double nArTimeout @unit(s) = default(1s); // local transmit confirmation guard for CTS
        double nBsTimeout @unit(s) = default(1s); // timeout waiting for peer Flow Control after FF or CF block end (N_Bs)
        double nCrTimeout @unit(s) = default(1s); // timeout waiting for the next Consecutive Frame during reassembly (N_Cr)
        @signal[packetReceivedFromUpper](type=inet::Packet); // emitted with each SDU or pass-through packet received from upper layers
        @signal[packetSentToLower](type=inet::Packet); // emitted with each ISO-TP or pass-through CAN frame sent to lower layers
        @signal[packetReceivedFromLower](type=inet::Packet); // emitted with each CAN frame received from lower layers
        @signal[packetSentToUpper](type=inet::Packet); // emitted with each reassembled SDU or pass-through CAN frame delivered upward
        @signal[packetDropped](type=inet::Packet); // emitted with each dropped packet and its drop details
        @signal[isotpError](type=long); // emitted with the IsoTpResult error code on timeout, overflow, sequence, or flow-status error
        @statistic[packetSentToLower](title="ISO-TP frames sent"; record=count; interpolationmode=none); // total count of ISO-TP CAN frames sent to lower layers
        @statistic[packetSentToUpper](title="ISO-TP SDUs received"; record=count,"sum(packetBytes)"; interpolationmode=none); // count and total bytes of reassembled ISO-TP SDUs delivered upward
        @statistic[isotpError](title="ISO-TP errors"; record=count,vector; interpolationmode=none); // count and vector of ISO-TP protocol error codes
    gates:
        input upperLayerIn; // input gate receiving upper-layer SDUs or pass-through CAN requests
        output upperLayerOut; // output gate delivering reassembled SDUs or pass-through CAN frames upward
        input lowerLayerIn; // input gate receiving CAN frames from the link-layer dispatcher
        output lowerLayerOut; // output gate sending encoded ISO-TP CAN frames downward
}
