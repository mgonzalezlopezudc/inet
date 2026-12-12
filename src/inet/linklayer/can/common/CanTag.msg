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

enum CanErrorType
{
    CAN_ERR_NONE    = 0;
    CAN_ERR_BIT     = 1;
    CAN_ERR_STUFF   = 2;
    CAN_ERR_CRC     = 3;
    CAN_ERR_FORM    = 4;
    CAN_ERR_ACK     = 5;
    CAN_ERR_BUS_OFF = 6;
    CAN_ERR_PCRC    = 7;
};

//
// Base metadata tag carrying CAN frame attributes between upper layers and CanMac.
//
class CanTag extends TagBase
{
    CanFrameFormat frameFormat = CAN_CBFF;
    uint32_t canId = 0;
    bool rtr = false;
    bool brs = false;
    bool esi = false;
    bool sec = false;
    bool rrs = false;
    uint8_t sdt = 0;
    uint8_t vcid = 0;
    uint32_t af = 0;
    uint16_t dlc = 0; // optional explicit DLC (used e.g. for RTR or len8_dlc)
}

//
// Attached by upper layers (CanApp, IsoTp) to request CAN frame transmission.
//
class CanReq extends CanTag
{
}

//
// Attached by CanMac to received packets delivered upward.
//
class CanInd extends CanTag
{
    bool acked = true;
    bps rxBitrate = bps(0);
}

//
// Attached or emitted by CanMac to report bus/controller errors.
//
class CanErrorInd extends TagBase
{
    CanErrorType errorType = CAN_ERR_NONE;
    CanErrorState errorState = CAN_ERROR_ACTIVE;
    int tec = 0;
    int rec = 0;
}
