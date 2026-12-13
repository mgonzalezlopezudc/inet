//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.packet.chunk.Chunk;

namespace inet::can;

//
// CAN frame format variants per ISO 11898-1:2024.
//
// @see ~CanFrameHeader, ~CanTag
//
enum CanFrameFormat
{
    CAN_CBFF = 0; // Classical Base Frame Format (11-bit ID, 0..8 B payload)
    CAN_CEFF = 1; // Classical Extended Frame Format (29-bit ID, 0..8 B payload)
    CAN_FBFF = 2; // CAN FD Base Frame Format (11-bit ID, 0..64 B payload)
    CAN_FEFF = 3; // CAN FD Extended Frame Format (29-bit ID, 0..64 B payload)
    CAN_XL   = 4; // CAN XL Frame Format (11-bit Priority ID, 1..2048 B payload)
};

//
// CAN error confinement states per ISO 11898-1:2024 Clause 8.1.4.
//
// @see ~CanMac, ~CanErrorInd
//
enum CanErrorState
{
    CAN_ERROR_ACTIVE  = 0; // Normal error-active state (TEC <= 127 and REC <= 127); emits active error flags
    CAN_ERROR_PASSIVE = 1; // Error-passive state (TEC > 127 or REC > 127); emits passive error flags and Suspend Transmission
    CAN_BUS_OFF       = 2; // Bus-off state (TEC > 255); detached from bus until 128x11-bit recessive recovery
};

//
// CAN frame header chunk representing Classical CAN, CAN FD, and CAN XL headers.
//
// Serializes to the 8-byte (Classical CAN / CAN FD) or 12-byte (CAN XL)
// SocketCAN DLT 227 header prefix per LINKTYPE_CAN_SOCKETCAN and Linux
// `include/uapi/linux/can.h`.
//
// @see ~CanFrameFormat, ~CanTag, ~CanMac
//
class CanFrameHeader extends FieldsChunk
{
    chunkLength = B(8); // serialized header length: 8 B for Classical CAN / CAN FD, 12 B for CAN XL

    CanFrameFormat frameFormat = CAN_CBFF; // CAN frame format variant (CAN_CBFF, CAN_CEFF, CAN_FBFF, CAN_FEFF, or CAN_XL)
    uint32_t canId = 0; // 11-bit Base/Priority ID (0..0x7FF) or 29-bit Extended ID (0..0x1FFFFFFF)
    bool rtr = false;   // Remote Transmission Request flag (Classical CAN only)
    bool ide = false;   // Identifier Extension flag (true for CAN_CEFF and CAN_FEFF)
    bool fdf = false;   // FD Format flag (true for CAN_FBFF, CAN_FEFF, and CAN_XL)
    bool brs = false;   // Bit Rate Switch flag (CAN FD only)
    bool esi = false;   // Error State Indicator flag (CAN FD only)
    bool err = false;   // SocketCAN error frame flag
    bool xlf = false;   // CAN XL Format flag (mandatory true for CAN_XL)
    bool sec = false;   // Simple Extended Content flag (CAN XL only)
    bool rrs = false;   // Remote Request Substitution flag (CAN XL only)
    uint8_t sdt = 0;    // CAN XL Service Data Unit (SDU) Type (CiA 611-1)
    uint8_t vcid = 0;   // CAN XL Virtual CAN Network ID (8-bit)
    uint32_t af = 0;    // CAN XL Acceptance Field (32-bit)
    uint16_t dlc = 0;           // Data Length Code (0..15 for CC/FD; 0..2047 representing len-1 for CAN XL)
    uint16_t payloadLength = 0; // payload length in bytes (0..8 for CC, 0..64 for FD, 1..2048 for XL)
    uint32_t headerCrc = 0;     // 13-bit Header Preface CRC (PCRC) for CAN XL
    uint32_t crc = 0;           // Frame CRC (CRC-15 for CC, CRC-17/21 for FD, 32-bit FCRC for XL)
}
