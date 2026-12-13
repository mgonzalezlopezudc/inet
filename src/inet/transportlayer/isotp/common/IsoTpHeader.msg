//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace inet::isotp;

//
// ISO 15765-2:2024 Network Protocol Control Information (N_PCI) frame types.
//
// @see ~IsoTpHeader, ~IsoTp
//
enum IsoTpPciType
{
    ISOTP_SF = 0; // Single Frame (unsegmented SDU)
    ISOTP_FF = 1; // First Frame (initial segment carrying total SDU length)
    ISOTP_CF = 2; // Consecutive Frame (subsequent segment with sequence number)
    ISOTP_FC = 3; // Flow Control (receiver CTS, WAIT, or OVFLW feedback)
};

//
// ISO 15765-2:2024 Flow Control (FC) flow status codes.
//
// @see ~IsoTpHeader, ~IsoTp
//
enum IsoTpFlowStatus
{
    ISOTP_FS_CTS   = 0; // Continue To Send
    ISOTP_FS_WAIT  = 1; // Wait (pause transmission and reset N_Bs timer)
    ISOTP_FS_OVFLW = 2; // Overflow (abort transmission due to insufficient RX buffer)
};

//
// ISO 15765-2:2024 Protocol Control Information (N_PCI) header chunk.
//
// Supports Classical CAN (8 B), CAN FD (up to 64 B with Single Frame and First
// Frame escape lengths), and optional Extended Addressing (1-byte `N_TA` prefix
// preceding the `N_PCI` byte).
//
// @see ~IsoTpPciType, ~IsoTpFlowStatus, ~IsoTp
//
class IsoTpHeader extends FieldsChunk
{
    chunkLength = B(1); // serialized N_PCI header length (1..6 B depending on PCI type, length escapes, and extended addressing)
    IsoTpPciType pciType = ISOTP_SF; // ISO-TP frame type (ISOTP_SF, ISOTP_FF, ISOTP_CF, or ISOTP_FC)
    bool extendedAddressing = false; // true when a 1-byte target address (N_TA) precedes N_PCI
    uint8_t targetAddress = 0;       // Network Target Address (N_TA, first byte when extendedAddressing is true)
    uint32_t dataLength = 0;         // SDU length encoded in SF (SF_DL) or FF (FF_DL)
    uint8_t sequenceNumber = 0;      // Consecutive Frame sequence number (SN, 0..15)
    IsoTpFlowStatus flowStatus = ISOTP_FS_CTS; // Flow Control status (ISOTP_FS_CTS, ISOTP_FS_WAIT, or ISOTP_FS_OVFLW)
    uint8_t blockSize = 0;           // Flow Control Block Size (BS; 0 permits unlimited CFs per block)
    uint8_t stMin = 0;               // Flow Control Separation Time Minimum (STmin: 0x00..0x7F ms; 0xF1..0xF9 = 100..900 us)
}
