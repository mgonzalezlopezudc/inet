//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.Units;
import inet.linklayer.can.common.CanFrameHeader;

namespace inet::physicallayer;

enum CanSignalType
{
    CAN_SIG_ARB_BID        = 0;
    CAN_SIG_ARB_LOST       = 1;
    CAN_SIG_ARB_WON        = 2;
    CAN_SIG_DATA_FRAME     = 3;
    CAN_SIG_TX_ACKED       = 4;
    CAN_SIG_ACK_ERROR      = 5;
    CAN_SIG_ERROR_FRAME    = 6;
    CAN_SIG_OVERLOAD_FRAME = 7;
    CAN_SIG_BUS_IDLE       = 8;
    CAN_SIG_WITHDRAW       = 9;
    CAN_SIG_REJOIN         = 10;
};

//
// Physical-layer signal exchanged between CanPhy and CanBus.
//
packet CanSignal
{
    CanSignalType signalType = CAN_SIG_DATA_FRAME;
    inet::can::CanFrameFormat frameFormat = inet::can::CAN_CBFF;
    uint32_t canId = 0;
    bool rtr = false;
    bps nominalBitrate = bps(500000);
    bps fdDataBitrate = bps(2000000);
    bps xlDataBitrate = bps(10000000);
    simtime_t frameDuration = SIMTIME_ZERO;
    simtime_t ifsDuration = SIMTIME_ZERO;
    bool activeErrorFlag = false;
    bool bitErrorInjected = false;
}
