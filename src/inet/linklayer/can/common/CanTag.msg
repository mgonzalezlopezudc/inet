//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.TagBase;
import inet.common.Units;
import inet.linklayer.can.common.CanFrameHeader;

namespace inet::can;

//
// CAN bus and controller error types per ISO 11898-1:2024.
//
// @see ~CanErrorInd, ~CanMac, ~CanPhy
//
enum CanErrorType
{
    CAN_ERR_NONE    = 0; // No error
    CAN_ERR_BIT     = 1; // Bit monitoring error (transmitted bit differs from sampled bus bit)
    CAN_ERR_STUFF   = 2; // Bit-stuffing rule violation
    CAN_ERR_CRC     = 3; // Frame CRC (or CAN XL FCRC) check failure
    CAN_ERR_FORM    = 4; // Fixed-form bit field violation (e.g. delimiter, EOF, or unsupported FDF/resXL)
    CAN_ERR_ACK     = 5; // Missing dominant acknowledgment in the ACK slot
    CAN_ERR_BUS_OFF = 6; // Controller entered bus-off fault confinement state
    CAN_ERR_PCRC    = 7; // CAN XL Header Preface CRC (PCRC) check failure
};

//
// Base metadata tag carrying CAN frame attributes between upper layers and ~CanMac.
//
// @see ~CanReq, ~CanInd, ~CanFrameHeader, ~CanMac
//
class CanTag extends TagBase
{
    CanFrameFormat frameFormat = CAN_CBFF; // CAN frame format variant (CAN_CBFF, CAN_CEFF, CAN_FBFF, CAN_FEFF, or CAN_XL)
    uint32_t canId = 0; // 11-bit Base/Priority ID (0..0x7FF) or 29-bit Extended ID (0..0x1FFFFFFF)
    bool rtr = false; // Remote Transmission Request flag (Classical CAN only)
    bool brs = false; // Bit Rate Switch flag (CAN FD only)
    bool esi = false; // Error State Indicator flag (CAN FD only)
    bool sec = false; // Simple Extended Content flag (CAN XL only)
    bool rrs = false; // Remote Request Substitution flag (CAN XL only)
    uint8_t sdt = 0; // CAN XL Service Data Unit (SDU) Type (CiA 611-1)
    uint8_t vcid = 0; // CAN XL Virtual CAN Network ID (8-bit)
    uint32_t af = 0; // CAN XL Acceptance Field (32-bit)
    uint16_t dlc = 0; // optional explicit DLC (used e.g. for Classical CAN RTR or len8_dlc)
}

//
// Request tag attached by upper layers (~CanApp, ~IsoTp) to transmit a CAN frame.
//
// @see ~CanTag, ~CanApp, ~IsoTp, ~CanMac
//
class CanReq extends CanTag
{
}

//
// Indication tag attached by ~CanMac to received CAN packets delivered upward.
//
// @see ~CanTag, ~CanMac, ~CanApp, ~IsoTp
//
class CanInd extends CanTag
{
    bool acked = true; // true if the received or looped-back frame was acknowledged on the bus
    bps rxBitrate = bps(0); // effective data-phase bit rate of the received frame
}

//
// Error indication tag attached or emitted by ~CanMac to report bus or controller errors.
//
// @see ~CanErrorType, ~CanErrorState, ~CanMac
//
class CanErrorInd extends TagBase
{
    CanErrorType errorType = CAN_ERR_NONE; // detected or reported CAN error type
    CanErrorState errorState = CAN_ERROR_ACTIVE; // controller fault confinement state after the error
    int tec = 0; // Transmit Error Counter (TEC) value after the error
    int rec = 0; // Receive Error Counter (REC) value after the error
}
