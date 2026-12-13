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

//
// Control and frame signal types exchanged between ~CanPhy and ~CanBus (and
// relayed to ~CanMac) to coordinate arbitration, delivery, errors, and state.
//
// @see ~CanSignal, ~CanPhy, ~CanBus, ~CanMac
//
enum CanSignalType
{
    CAN_SIG_ARB_BID        = 0;  // Arbitration bid submitted by a node carrying the encapsulated frame
    CAN_SIG_ARB_LOST       = 1;  // Notification to a bidder that lost CSMA/CR arbitration
    CAN_SIG_ARB_WON        = 2;  // Notification to the winning bidder(s) that won CSMA/CR arbitration
    CAN_SIG_DATA_FRAME     = 3;  // Validated CAN frame delivered to compatible receivers (or external loopback)
    CAN_SIG_TX_ACKED       = 4;  // Positive acknowledgment notification to the winning transmitter after ACK/EOF
    CAN_SIG_ACK_ERROR      = 5;  // Missing dominant ACK slot notification to the active transmitter
    CAN_SIG_ERROR_FRAME    = 6;  // Error frame indication sent toward bus or controllers on error detection
    CAN_SIG_OVERLOAD_FRAME = 7;  // Overload frame request or notification during Intermission (IFS)
    CAN_SIG_BUS_IDLE       = 8;  // Notification that Intermission (or 11-bit protocol-exception integration) ended
    CAN_SIG_WITHDRAW       = 9;  // Node interface withdrawal from the bus (lifecycle down / internal loopback)
    CAN_SIG_REJOIN         = 10; // Node interface rejoin to the bus after lifecycle startup
    CAN_SIG_PORT_CONFIG    = 11; // Port capability, mode, error-state, and bit-timing advertisement to CanBus
    CAN_SIG_FRAME_START    = 12; // Frame-start notification to PHYs with local RX fault schedules
    CAN_SIG_RX_ERROR_IND   = 13; // Local RX fault trigger delivered from CanPhy or CanBus to CanMac
    CAN_SIG_RECESSIVE_SEQ  = 14; // Notification of 11 consecutive recessive bit occurrences (bus-off recovery)
    CAN_SIG_BUS_BUSY       = 15; // Notification that the bus is currently busy when a node joins or recovers
    CAN_SIG_ARB_DEFERRED   = 16; // Notification that a bid arrived while the bus was busy and must retry after idle
};

//
// Physical-layer control and data signal exchanged between ~CanPhy and ~CanBus.
//
// Carries arbitration bids (encapsulating the CAN frame packet), bus control
// notifications, fault-injection attributes, and per-port bit-timing and
// capability parameters.
//
// @see ~CanSignalType, ~CanPhy, ~CanBus, ~CanMac
//
packet CanSignal
{
    CanSignalType signalType = CAN_SIG_DATA_FRAME; // signal kind identifying the bus control or frame event
    inet::can::CanFrameFormat frameFormat = inet::can::CAN_CBFF; // CAN frame format of the associated frame or bid
    uint32_t canId = 0; // CAN identifier associated with the bid or frame
    bool rtr = false; // Remote Transmission Request flag of the bid or frame
    bps nominalBitrate = bps(500000); // nominal (arbitration) bit rate configured on the sending PHY
    bps fdDataBitrate = bps(2000000); // CAN FD data-phase bit rate configured on the sending PHY
    bps xlDataBitrate = bps(10000000); // CAN XL data-phase bit rate configured on the sending PHY
    simtime_t frameDuration = SIMTIME_ZERO; // total on-wire frame duration (arbitration through EOF)
    simtime_t ifsDuration = SIMTIME_ZERO; // Intermission (3 nominal bit times) duration after the frame
    simtime_t remainingFrameDuration = SIMTIME_ZERO; // remaining duration when resuming or reporting mid-frame events
    bool activeErrorFlag = false; // true if an error detector emits an active (dominant) error flag
    bool bitErrorInjected = false; // true when CanPhy injected a fault onto this bid or frame
    bool dominantFinalEofBit = false; // true if the final EOF bit is driven dominant (triggers overload)
    bool dominantPenultimateEofBit = false; // true if the penultimate EOF bit is driven dominant (triggers form error)
    inet::can::CanErrorType errorType = inet::can::CAN_ERR_NONE; // specific CAN error type associated with an error or fault signal
    bool isErrorDetector = false; // true if the receiving node is the detector of the error (+8 TX / passive flag rules)
    bool dominantAfterErrorFlag = false; // true if a dominant bit followed a passive error flag (+8 REC/TEC)
    bool duringArbitration = false; // true if the error occurred during the arbitration field
    int controllerCapability = 3; // encoded CanControllerCapability enum (0=classic, 1=fdTolerant, 2=fd, 3=xl)
    bool listenOnly = false; // true if the port is in listen-only bus-monitoring mode
    bool restrictedOperation = false; // true if the port is in restricted operation mode
    bool errorSignalling = true; // true if error signalling is enabled on the port (false only in CAN XL)
    bool protocolExceptionHandling = true; // true if the port enters protocol exception on recessive FD res or XL resXL
    inet::can::CanErrorState errorState = inet::can::CAN_ERROR_ACTIVE; // current fault confinement state of the port
    bool busOffRestartRequested = false; // true when the bus-off node requests 128x11-bit recessive recovery monitoring
    int recessiveOccurrences = 0; // count of consecutive 11-bit recessive sequences carried in CAN_SIG_RECESSIVE_SEQ
    bool busBusy = false; // current bus busy status
    int errorBitPosition = -1; // zero-based on-wire bit position of an injected error (-1 if unpositioned)
    bool hasRxFaultSchedule = false; // true if the port PHY requires CAN_SIG_FRAME_START notifications for RX faults
    bool localFaultOnly = false; // true when injected faults apply only locally rather than across the bus
    uint8_t wireBits[]; // encoded on-wire bitstream (0 = dominant, 1 = recessive) used for collision and sampling checks
    bool bitTimingCheckEnabled = false; // true if the port advertised bit-timing parameters for CanBus compatibility checks
    int timeQuanta = 16; // nominal bit time duration in Time Quanta (TQ)
    int propSeg = 5; // Propagation Segment length in Time Quanta (TQ)
    int phaseSeg1 = 6; // Phase Buffer Segment 1 length in Time Quanta (TQ)
    int phaseSeg2 = 4; // Phase Buffer Segment 2 length in Time Quanta (TQ)
    int sjw = 2; // Synchronization Jump Width in Time Quanta (TQ)
    double oscillatorTolerance = 0; // fractional oscillator frequency tolerance advertised for timing checks
    bool sampleAlignedBrs = false; // true if BRS and CRC delimiter switch bit rates at their sample points
    double nominalSamplePoint = 0.75; // fractional nominal-phase sample point in (0, 1)
    double fdDataSamplePoint = 0.75; // fractional CAN FD data-phase sample point in (0, 1)
    simtime_t txBitErrorOffset = -1; // local data-phase bit-error offset from SOF due to transceiver loop delay (-1 if none)
}
