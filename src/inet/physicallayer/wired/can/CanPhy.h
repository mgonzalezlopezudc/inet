//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANPHY_H
#define __INET_CANPHY_H

#include <set>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"

namespace inet {
namespace physicallayer {

/**
 * CAN physical-layer transceiver module bridging CanMac and CanBus.
 *
 * Computes frame bitstreams and durations, models transceiver loop delay and
 * Transmitter Delay Compensation (TDC / secondary sample point), checks bit
 * timing configuration parameters, and injects deterministic or stochastic
 * (FER, BER, Gilbert-Elliott burst, and overload) faults.
 */
class INET_API CanPhy : public SimpleModule
{
  protected:
    /**
     * Stochastic bit-error fault model.
     */
    enum class FaultModel {
        NONE, ///< No stochastic bit errors injected.
        BER,  ///< Independent per-bit error rates for nominal and data phases.
        BURST ///< Two-state Gilbert-Elliott burst bit-error model.
    };

    /// @name Bit-timing and transceiver parameters
    /// @{
    bps nominalBitrate = bps(500000);                          ///< Configured nominal (arbitration) bit rate.
    bps fdDataBitrate = bps(2000000);                          ///< Configured CAN FD data-phase bit rate.
    bps xlDataBitrate = bps(10000000);                         ///< Configured CAN XL data-phase bit rate.
    can::CanStuffingMode stuffingMode = can::CanStuffingMode::EXACT; ///< Bit-stuffing duration model.
    bool enableBitTimingCheck = false;                         ///< Advertise local bit-timing config to CanBus for compatibility/sampling checks.
    int timeQuanta = 16;                                       ///< Total time quanta per nominal/data bit time.
    int propSeg = 5;                                           ///< Propagation Segment length in time quanta.
    int phaseSeg1 = 6;                                         ///< Phase Buffer Segment 1 length in time quanta.
    int phaseSeg2 = 4;                                         ///< Phase Buffer Segment 2 length in time quanta.
    int sjw = 2;                                               ///< Synchronization Jump Width in time quanta.
    double oscillatorTolerance = 0.0;                          ///< Oscillator frequency tolerance df for bus timing checks.
    bool sampleAlignedBrs = false;                             ///< Align BRS and CRC-delimiter rate switching to sample points.
    double fdDataSamplePoint = 0.75;                           ///< Fractional CAN FD data-phase sample point in (0, 1).
    simtime_t transceiverLoopDelay = SIMTIME_ZERO;             ///< Physical TX-to-RX transceiver loop delay.
    bool enableTransmitterDelayCompensation = false;           ///< Enable Secondary Sample Point (SSP) TDC in FD/XL data phase.
    int fdSspOffset = -1;                                      ///< Explicit CAN FD SSP offset in time quanta (-1 = default sample point).
    int xlSspOffset = -1;                                      ///< Explicit CAN XL SSP offset in time quanta (-1 = default sample point).
    bool errorSignalling = true;                               ///< Tracked MAC error signalling capability.
    /// @}

    /// @name Fault injection state
    /// @{
    double frameErrorRate = 0.0;                               ///< Per-TX-attempt random frame error probability.
    FaultModel faultModel = FaultModel::NONE;                  ///< Active stochastic bit-error model.
    double nominalBitErrorRate = 0.0;                          ///< Per-bit error probability in nominal phase (`FaultModel::BER`).
    double dataBitErrorRate = 0.0;                             ///< Per-bit error probability in data phase (`FaultModel::BER`).
    double burstGoodToBadProb = 0.01;                          ///< Transition probability from Good to Bad state (`FaultModel::BURST`).
    double burstBadToGoodProb = 0.1;                           ///< Transition probability from Bad to Good state (`FaultModel::BURST`).
    double burstGoodBitErrorRate = 0.0;                        ///< Bit error probability in Good state (`FaultModel::BURST`).
    double burstBadBitErrorRate = 0.1;                         ///< Bit error probability in Bad state (`FaultModel::BURST`).
    bool burstInBadState = false;                              ///< Current Gilbert-Elliott Markov chain state.
    can::CanErrorType injectedErrorType = can::CAN_ERR_BIT;    ///< CAN error type tagged onto injected faults.
    bool localFaultOnly = false;                               ///< True for local-only fault scope; false for bus-wide faults.
    std::set<int> errorFrameIndices;                           ///< 1-based TX attempt indices scheduled for fault injection.
    std::set<int> rxErrorFrameIndices;                         ///< 1-based RX frame-start indices scheduled for local RX fault injection.
    std::set<int> overloadFrameIndices;                        ///< 1-based RX frame-completion indices triggering overload bursts.
    int overloadBurstCount = 1;                                ///< Number of consecutive overload frames per triggered burst.
    int pendingOverloadBurst = 0;                              ///< Remaining overload frames in the active burst.
    int txAttemptCount = 0;                                    ///< Counter of outgoing arbitration bids processed.
    int rxStartCount = 0;                                      ///< Counter of `CAN_SIG_FRAME_START` notifications received.
    int rxCompleteCount = 0;                                   ///< Counter of completed `CAN_SIG_DATA_FRAME` receptions.
    bool injectFinalEofBit = false;                            ///< Inject dominant fault in the final EOF bit when triggered.
    bool injectPenultimateEofBit = false;                      ///< Inject dominant fault in the penultimate EOF bit when triggered.
    cMessage *overloadBurstTimer = nullptr;                    ///< Self-message spacing consecutive overload frames in a burst.
    /// @}

    /// @name Statistics signals
    /// @{
    static simsignal_t canDynamicStuffBitsSignal;              ///< Emitted with dynamic stuff bit count of each TX bid.
    static simsignal_t canFixedStuffBitsSignal;                ///< Emitted with fixed stuff bit count of each TX bid.
    static simsignal_t canInjectedErrorTypeSignal;             ///< Emitted with injected CanErrorType on TX fault injection.
    static simsignal_t canInjectedErrorBitPosSignal;           ///< Emitted with injected bit position (-1 if unpositioned).
    /// @}

  protected:
    /**
     * Initializes PHY bit-timing, TDC, and fault-injection parameters and
     * advertises local timing/RX-fault capabilities to CanBus if enabled.
     */
    virtual void initialize() override;

    /**
     * Processes signals between CanMac (`upperLayerIn`) and CanBus (`phys$i`/`phys$o`),
     * plus `overloadBurstTimer` self-messages.
     *
     * @param msg Incoming CanSignal or timer self-message.
     */
    virtual void handleMessage(cMessage *msg) override;

    /**
     * Destroys the CanPhy instance and cancels/deletes `overloadBurstTimer`.
     */
    virtual ~CanPhy();

    /**
     * Evaluates deterministic schedules, FER, BER, and burst models to decide
     * whether a fault occurs on a TX attempt or RX frame.
     *
     * @param nNomBits Number of nominal-rate bits in the evaluation window.
     * @param nDataBits Number of data-phase bits in the evaluation window.
     * @param outBitPos Output bit position of the injected error (-1 if frame-level).
     * @param isTx True when evaluating an outgoing TX bid; false for RX local faults.
     * @return True if a fault should be injected.
     */
    bool evaluateFault(int nNomBits, int nDataBits, int& outBitPos, bool isTx);

    /**
     * Samples the first bit-error offset across @p totalBits under the
     * two-state Gilbert-Elliott burst model.
     *
     * @param totalBits Total bits in the frame evaluation window.
     * @return Zero-based bit index of the first error, or -1 if error-free.
     */
    int sampleBurstFirstError(int totalBits);

    /**
     * Parses a fault model string (`"none"`, `"ber"`, `"burst"`).
     *
     * @param str Fault model configuration string.
     * @return Parsed FaultModel enumerator.
     */
    static FaultModel parseFaultModel(const char *str);

    /**
     * Parses an injected error type string (`"bit"`, `"eof"`, `"eofPenultimate"`,
     * `"stuff"`, `"crc"`, `"pcrc"`, `"form"`, `"ack"`).
     *
     * @param str Error type configuration string.
     * @return Parsed CanErrorType enumerator.
     */
    static can::CanErrorType parseErrorType(const char *str);

    /**
     * Computes the earliest transmitter data-phase bit error offset caused by
     * `transceiverLoopDelay` with or without Transmitter Delay Compensation (TDC).
     *
     * @param wire On-wire frame bitstream.
     * @param xl True for CAN XL frames; false for CAN FD frames.
     * @return Time offset from SOF to error detection, or `-1` if no loop-delay mismatch occurs.
     */
    simtime_t getTxBitErrorOffset(const can::CanFrameBitstream& wire, bool xl) const;

    /**
     * Sends a `CAN_SIG_OVERLOAD_FRAME` signal to CanBus.
     */
    void sendOverloadSignal();
};

} // namespace physicallayer
} // namespace inet

#endif
