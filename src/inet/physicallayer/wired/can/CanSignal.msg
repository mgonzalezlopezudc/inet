//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.INETDefs;
import inet.common.Units;
import inet.linklayer.can.common.CanFrameHeader;
import inet.linklayer.can.common.CanTag;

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
    CAN_SIG_PORT_CONFIG    = 11;
    CAN_SIG_FRAME_START    = 12;
    CAN_SIG_RX_ERROR_IND   = 13;
    CAN_SIG_RECESSIVE_SEQ  = 14;
    CAN_SIG_BUS_BUSY       = 15;
    CAN_SIG_ARB_DEFERRED   = 16;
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
    simtime_t remainingFrameDuration = SIMTIME_ZERO;
    bool activeErrorFlag = false;
    bool bitErrorInjected = false;
    bool dominantFinalEofBit = false;
    bool dominantPenultimateEofBit = false;
    inet::can::CanErrorType errorType = inet::can::CAN_ERR_NONE;
    bool isErrorDetector = false;
    bool dominantAfterErrorFlag = false;
    bool duringArbitration = false;
    int controllerCapability = 3;
    bool listenOnly = false;
    bool restrictedOperation = false;
    bool errorSignalling = true;
    bool protocolExceptionHandling = true;
    inet::can::CanErrorState errorState = inet::can::CAN_ERROR_ACTIVE;
    bool busOffRestartRequested = false;
    int recessiveOccurrences = 0;
    bool busBusy = false;
    int errorBitPosition = -1;
    bool hasRxFaultSchedule = false;
    bool localFaultOnly = false;
    uint8_t wireBits[];
    bool bitTimingCheckEnabled = false;
    int timeQuanta = 16;
    int propSeg = 5;
    int phaseSeg1 = 6;
    int phaseSeg2 = 4;
    int sjw = 2;
    double oscillatorTolerance = 0;
    bool sampleAlignedBrs = false;
    double nominalSamplePoint = 0.75;
    double fdDataSamplePoint = 0.75;
    simtime_t txBitErrorOffset = -1; // local data-phase bit error flag start, measured from SOF
}
