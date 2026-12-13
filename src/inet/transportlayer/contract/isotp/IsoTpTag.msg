//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.TagBase;

namespace inet::isotp;

//
// Result status codes for ISO 15765-2 (ISO-TP) transport operations.
//
// @see ~IsoTp, ~IsoTpErrorInd
//
enum IsoTpResult
{
    ISOTP_N_OK           = 0;  // Transfer completed without error.
    ISOTP_N_TIMEOUT_A    = 1;  // CAN frame transmission confirmation timeout (N_As / N_Ar).
    ISOTP_N_TIMEOUT_BS   = 2;  // Sender timed out waiting for a Flow Control frame (N_Bs).
    ISOTP_N_TIMEOUT_CR   = 3;  // Receiver timed out waiting for the next Consecutive Frame (N_Cr).
    ISOTP_N_WRONG_SN     = 4;  // Received Consecutive Frame with an unexpected sequence number.
    ISOTP_N_INVALID_FS   = 5;  // Received Flow Control frame with an invalid FlowStatus value.
    ISOTP_N_WFT_OVRN     = 6;  // Exceeded maximum number of consecutive Flow Control WAIT frames (N_WFTmax).
    ISOTP_N_BUFFER_OVFLW = 7;  // Receiver reported buffer overflow (FS = OVFLW) or SDU exceeded rxMaxBufferSize.
};

//
// Base tag carrying ISO-TP addressing metadata shared between ~IsoTpReq and
// ~IsoTpInd.
//
// @see ~IsoTp, ~IsoTpReq, ~IsoTpInd
//
class IsoTpTag extends TagBase
{
    bool extendedAddressing = false;  // True when ISO-TP extended addressing (1-byte N_TA prefix) is enabled.
    uint8_t targetAddress = 0;        // Network target address byte (N_TA) used when extendedAddressing is true.
}

//
// Request tag attached by upper-layer applications when sending a message
// through ~IsoTp.
//
// @see ~IsoTp, ~IsoTpTag, ~IsoTpInd
//
class IsoTpReq extends IsoTpTag
{
    uint32_t txCanId = 0;      // Override CAN identifier for outgoing frames (0 uses the IsoTp module's txCanId parameter).
    uint32_t rxCanId = 0;      // Override CAN identifier expected for Flow Control responses (0 uses rxCanId parameter).
    bool functional = false;   // True for functional (broadcast, single-frame only) addressing; false for physical addressing.
}

//
// Indication tag attached by ~IsoTp to reassembled messages delivered to
// upper-layer applications.
//
// @see ~IsoTp, ~IsoTpTag, ~IsoTpReq
//
class IsoTpInd extends IsoTpTag
{
    uint32_t rxCanId = 0;      // CAN identifier on which the ISO-TP message was received.
}

//
// Error indication tag reporting an ISO-TP protocol failure or timeout.
//
// @see ~IsoTp, ~IsoTpResult
//
class IsoTpErrorInd extends TagBase
{
    IsoTpResult result = ISOTP_N_OK;  // ISO 15765-2 error code describing the failure.
    uint32_t canId = 0;               // CAN identifier associated with the failed transfer.
}
