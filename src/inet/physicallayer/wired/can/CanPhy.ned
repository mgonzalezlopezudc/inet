//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

import inet.common.SimpleModule;

//
// CAN physical-layer transceiver bridging ~CanMac and ~CanBus.
//
// Computes on-wire CAN bitstreams and bit-stuffed frame durations using
// `nominalBitrate`, `fdDataBitrate`, `xlDataBitrate`, and `stuffingMode`.
// Models physical `transceiverLoopDelay`, sample-aligned BRS/CRC-delimiter
// rate switching (`sampleAlignedBrs`), and Transmitter Delay Compensation
// (`enableTransmitterDelayCompensation`, `fdSspOffset`, `xlSspOffset`), and can
// advertise ISO 11898-1:2024 bit-timing configuration (`timeQuanta`, `propSeg`,
// `phaseSeg1`, `phaseSeg2`, `sjw`, `oscillatorTolerance`) to ~CanBus when
// `enableBitTimingCheck` is enabled. Also supports deterministic and stochastic
// fault and overload-frame injection (`frameErrorRate`, `faultModel`,
// `errorFrameSchedule`, `rxErrorFrameSchedule`, `overloadFrameSchedule`).
//
// @see ~ICanPhy, ~CanMac, ~CanBus, ~CanSignal
//
simple CanPhy extends SimpleModule like ICanPhy
{
    parameters:
        @class(CanPhy);
        @display("i=block/wrxtx");
        double nominalBitrate @unit(bps) = default(500kbps); // nominal CAN bit rate for arbitration, control fields, and Classical CAN
        double fdDataBitrate @unit(bps) = default(2Mbps); // fast data-phase bit rate used when CAN FD Bit Rate Switch (BRS) is active
        double xlDataBitrate @unit(bps) = default(10Mbps); // fast data-phase bit rate used for CAN XL frames
        string stuffingMode @enum("exact","average","worst-case","none") = default("exact"); // bit-stuffing duration model ("exact", "average", "worst-case", or "none")
        double frameErrorRate = default(0); // random per-transmission-attempt frame error injection probability in [0, 1]
        string faultModel @enum("none","ber","burst") = default("none"); // stochastic bit-error model ("none", independent "ber", or Gilbert-Elliott "burst")
        double nominalBitErrorRate = default(0); // per-bit error probability during the nominal-rate phase when faultModel is "ber"
        double dataBitErrorRate = default(0); // per-bit error probability during the data-rate phase when faultModel is "ber"
        double burstGoodToBadProb = default(0.01); // Gilbert-Elliott Good-to-Bad transition probability per bit ("burst" model)
        double burstBadToGoodProb = default(0.1); // Gilbert-Elliott Bad-to-Good transition probability per bit ("burst" model)
        double burstGoodBitErrorRate = default(0); // per-bit error probability while in the Good state ("burst" model)
        double burstBadBitErrorRate = default(0.1); // per-bit error probability while in the Bad state ("burst" model)
        string injectedErrorType @enum("bit","stuff","crc","pcrc","form","ack","eof","eofPenultimate") = default("bit"); // CAN error type tagged onto injected faults
        string faultScope @enum("bus","local") = default("bus"); // scope of injected faults ("bus" corrupts shared transmission; "local" triggers local RX fault)
        string errorFrameSchedule = default(""); // comma-separated 1-based TX bid indices scheduled for deterministic fault injection
        string rxErrorFrameSchedule = default(""); // comma-separated 1-based RX frame-start indices scheduled for local RX fault injection
        string overloadFrameSchedule = default(""); // comma-separated 1-based completed RX frame indices triggering Overload Frames at IFS
        int overloadBurstCount = default(1); // number of consecutive Overload Frames attempted per overload trigger (bus caps at 2 per IFS)
        bool enableBitTimingCheck = default(false); // advertise local bit-timing config to CanBus for ISO 11898-1:2024 Clauses 7.3.2-7.3.6 checks
        int timeQuanta = default(16); // nominal bit time duration in Time Quanta (TQ)
        int propSeg = default(5); // Propagation Segment length in Time Quanta (TQ)
        int phaseSeg1 = default(6); // Phase Buffer Segment 1 length in Time Quanta (TQ)
        int phaseSeg2 = default(4); // Phase Buffer Segment 2 length in Time Quanta (TQ)
        int sjw = default(2); // Synchronization Jump Width in Time Quanta (TQ)
        double oscillatorTolerance = default(0); // fractional oscillator frequency tolerance (e.g. 0.005 for 0.5%)
        bool sampleAlignedBrs = default(true); // switch bit rates at the sample points of BRS and CRC delimiter in CAN FD frames
        double fdDataSamplePoint = default(0.75); // fractional CAN FD data-phase sample point position within a data bit time
        double transceiverLoopDelay @unit(s) = default(0s); // physical delay from local transmit output to local receive input
        bool enableTransmitterDelayCompensation = default(false); // enable Secondary Sample Point (SSP) Transmitter Delay Compensation in FD/XL data phases
        int fdSspOffset = default(-1); // CAN FD secondary sample offset in minimum data TQ (-1 uses the normal data sample offset)
        int xlSspOffset = default(-1); // CAN XL secondary sample offset in minimum data TQ (-1 uses the normal data sample offset)
        @signal[canTxSampleOffset](type=simtime_t); // Analytical TX sample offset from each data-bit start
        @signal[canDynamicStuffBits](type=long); // emitted with the dynamic stuff-bit count of each outgoing frame bid
        @signal[canFixedStuffBits](type=long); // emitted with the fixed stuff-bit count of each outgoing frame bid
        @signal[canInjectedErrorType](type=long); // emitted with the CanErrorType code on TX fault injection
        @signal[canInjectedErrorBitPos](type=long); // emitted with the injected fault bit position (-1 if unpositioned)
        @statistic[canDynamicStuffBits](title="CAN dynamic stuff bits"; record=sum,histogram,vector; interpolationmode=none); // sum, histogram, and vector of dynamic stuff bits
        @statistic[canFixedStuffBits](title="CAN fixed stuff bits"; record=sum,histogram,vector; interpolationmode=none); // sum, histogram, and vector of fixed stuff bits
        @statistic[canInjectedErrorType](title="CAN injected error type"; record=count,vector; interpolationmode=none); // count and vector of injected error types
        @statistic[canInjectedErrorBitPos](title="CAN injected error bit position"; record=histogram,vector; interpolationmode=none); // histogram and vector of injected error bit positions
    gates:
        input upperLayerIn; // input gate receiving CanSignal messages from CanMac
        output upperLayerOut; // output gate delivering CanSignal messages to CanMac
        inout phys; // bidirectional physical gate connected to CanBus
}
