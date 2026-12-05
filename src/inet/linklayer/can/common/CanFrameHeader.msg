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
enum CanFrameFormat
{
    CAN_CBFF = 0; // Classical Base Frame Format (11-bit ID, 0..8 B)
    CAN_CEFF = 1; // Classical Extended Frame Format (29-bit ID, 0..8 B)
    CAN_FBFF = 2; // CAN FD Base Frame Format (11-bit ID, 0..64 B)
    CAN_FEFF = 3; // CAN FD Extended Frame Format (29-bit ID, 0..64 B)
    CAN_XL   = 4; // CAN XL Frame Format (11-bit Priority ID, 1..2048 B)
};

//
// CAN error confinement state per ISO 11898-1:2024 Clause 12 / Bosch CAN 2.0 Part B Section 7.
//
enum CanErrorState
{
    CAN_ERROR_ACTIVE  = 0;
    CAN_ERROR_PASSIVE = 1;
    CAN_BUS_OFF       = 2;
};

//
// CAN frame header chunk representing Classical CAN, CAN FD, and CAN XL headers.
// Serializes to the 8-byte (CC/FD) or 12-byte (XL) SocketCAN DLT 227 header prefix
// per LINKTYPE_CAN_SOCKETCAN and Linux include/uapi/linux/can.h.
//
class CanFrameHeader extends FieldsChunk
{
    chunkLength = B(8); // 8 B for CC/FD, 12 B for CAN XL

    CanFrameFormat frameFormat = CAN_CBFF;

    // 11-bit Base ID / Priority ID (0..0x7FF) or 29-bit Extended ID (0..0x1FFFFFFF)
    uint32_t canId = 0;

    // Classical CAN & CAN FD flags
    bool rtr = false;   // Remote Transmission Request (Classical CAN only)
    bool ide = false;   // Identifier Extension (true for CEFF/FEFF)
    bool fdf = false;   // FD Format (true for FBFF/FEFF/XL)
    bool brs = false;   // Bit Rate Switch (CAN FD only)
    bool esi = false;   // Error State Indicator (CAN FD only)
    bool err = false;   // SocketCAN error frame flag

    // CAN XL fields (ISO 11898-1:2024, Linux struct canxl_frame)
    bool xlf = false;   // CAN XL Format (mandatory true for CAN XL)
    bool sec = false;   // Simple Extended Content
    bool rrs = false;   // Remote Request Substitution
    uint8_t sdt = 0;    // SDU Type (CiA 611-1)
    uint8_t vcid = 0;   // Virtual CAN Network ID (8-bit)
    uint32_t af = 0;    // Acceptance Field (32-bit)

    // Length & DLC
    uint16_t dlc = 0;           // 0..15 for CC/FD; 0..2047 (len-1) for CAN XL
    uint16_t payloadLength = 0; // 0..8 (CC), 0..64 (FD), 1..2048 (XL)

    // CRC fields (computed or declared)
    uint32_t headerCrc = 0;     // 13-bit PCRC for CAN XL
    uint32_t crc = 0;           // CRC-15 (CC), CRC-17/21 (FD), 32-bit FCRC (XL)
}
