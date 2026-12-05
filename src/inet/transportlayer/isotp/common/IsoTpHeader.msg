//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace inet::isotp;

enum IsoTpPciType
{
    ISOTP_SF = 0; // Single Frame
    ISOTP_FF = 1; // First Frame
    ISOTP_CF = 2; // Consecutive Frame
    ISOTP_FC = 3; // Flow Control
};

enum IsoTpFlowStatus
{
    ISOTP_FS_CTS   = 0; // Continue To Send
    ISOTP_FS_WAIT  = 1; // Wait
    ISOTP_FS_OVFLW = 2; // Overflow
};

//
// ISO 15765-2:2024 Protocol Control Information (N_PCI) header chunk, supporting
// Classical CAN (8 B), CAN FD (up to 64 B with SF/FF escape lengths), and optional
// Extended Addressing (1-byte N_TA prefix).
//
class IsoTpHeader extends FieldsChunk
{
    chunkLength = B(1);
    IsoTpPciType pciType = ISOTP_SF;
    bool extendedAddressing = false;
    uint8_t targetAddress = 0;       // N_TA (first byte when extendedAddressing == true)
    uint32_t dataLength = 0;         // SF_DL or FF_DL
    uint8_t sequenceNumber = 0;      // CF SN (0..15)
    IsoTpFlowStatus flowStatus = ISOTP_FS_CTS;
    uint8_t blockSize = 0;           // FC BS (0 = unlimited)
    uint8_t stMin = 0;               // FC STmin (0x00..0x7F ms; 0xF1..0xF9 = 100..900 us)
}
