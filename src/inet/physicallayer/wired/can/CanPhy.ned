//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

import inet.common.SimpleModule;

//
// Thin CAN transceiver PHY bridging CanMac and CanBus. Owns nominal/FD/XL
// bitrates, bit-stuffing duration mode, and optional fault injection.
//
simple CanPhy extends SimpleModule like ICanPhy
{
    parameters:
        @class(CanPhy);
        @display("i=block/wrxtx");
        double nominalBitrate @unit(bps) = default(500kbps);
        double fdDataBitrate @unit(bps) = default(2Mbps);
        double xlDataBitrate @unit(bps) = default(10Mbps);
        string stuffingMode @enum("exact","average","worst-case","none") = default("exact");
        double frameErrorRate = default(0);          // random per-frame error injection probability
        string faultModel @enum("none","ber","burst") = default("none");
        double nominalBitErrorRate = default(0);     // per-bit error rate during nominal-bitrate phase
        double dataBitErrorRate = default(0);        // per-bit error rate during data-bitrate phase
        double burstGoodToBadProb = default(0.01);   // Gilbert-Elliott P(G -> B) per bit
        double burstBadToGoodProb = default(0.1);    // Gilbert-Elliott P(B -> G) per bit
        double burstGoodBitErrorRate = default(0);   // BER while in Good state
        double burstBadBitErrorRate = default(0.1);  // BER while in Bad state
        string injectedErrorType @enum("bit","stuff","crc","pcrc","form","ack","eof","eofPenultimate") = default("bit");
        string faultScope @enum("bus","local") = default("bus");
        string errorFrameSchedule = default("");     // comma-separated 1-based TX frame indices to corrupt
        string rxErrorFrameSchedule = default("");   // comma-separated 1-based RX frame indices to corrupt
        string overloadFrameSchedule = default("");  // comma-separated 1-based RX frame indices triggering Overload Frame at IFS
        int overloadBurstCount = default(1);         // number of consecutive Overload Frames to attempt per trigger
        bool enableBitTimingCheck = default(false);  // opt-in analytical ISO 11898-1:2024 Clauses 7.3.2–7.3.6 bit-timing & tolerance check
        int timeQuanta = default(16);                // nominal bit time in TQ
        int propSeg = default(5);                    // propagation segment in TQ
        int phaseSeg1 = default(6);                  // phase buffer segment 1 in TQ
        int phaseSeg2 = default(4);                  // phase buffer segment 2 in TQ
        int sjw = default(2);                        // synchronization jump width in TQ
        double oscillatorTolerance = default(0);     // fractional oscillator frequency tolerance (e.g., 0.005 = 0.5%)
        bool sampleAlignedBrs = default(true);       // CAN FD BRS and CRC delimiter switch at their sample points
        double fdDataSamplePoint = default(0.75);   // FD data-phase sample point as a fraction of bit time
        double transceiverLoopDelay @unit(s) = default(0s); // delay from local transmit output to local receive input
        bool enableTransmitterDelayCompensation = default(false);
        int fdSspOffset = default(-1);              // secondary sample offset in minimum data time quanta, -1 uses the normal data sample offset
        int xlSspOffset = default(-1);              // secondary sample offset in minimum data time quanta, -1 uses the normal data sample offset
        @signal[canDynamicStuffBits](type=long);
        @signal[canFixedStuffBits](type=long);
        @signal[canInjectedErrorType](type=long);
        @signal[canInjectedErrorBitPos](type=long);
        @statistic[canDynamicStuffBits](title="CAN dynamic stuff bits"; record=sum,histogram,vector; interpolationmode=none);
        @statistic[canFixedStuffBits](title="CAN fixed stuff bits"; record=sum,histogram,vector; interpolationmode=none);
        @statistic[canInjectedErrorType](title="CAN injected error type"; record=count,vector; interpolationmode=none);
        @statistic[canInjectedErrorBitPos](title="CAN injected error bit position"; record=histogram,vector; interpolationmode=none);
    gates:
        input upperLayerIn;
        output upperLayerOut;
        inout phys;
}
