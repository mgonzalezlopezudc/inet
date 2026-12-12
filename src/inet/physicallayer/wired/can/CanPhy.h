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

class INET_API CanPhy : public SimpleModule
{
  protected:
    enum class FaultModel {
        NONE,
        BER,
        BURST
    };

    bps nominalBitrate = bps(500000);
    bps fdDataBitrate = bps(2000000);
    bps xlDataBitrate = bps(10000000);
    can::CanStuffingMode stuffingMode = can::CanStuffingMode::EXACT;
    double frameErrorRate = 0.0;
    FaultModel faultModel = FaultModel::NONE;
    double nominalBitErrorRate = 0.0;
    double dataBitErrorRate = 0.0;
    double burstGoodToBadProb = 0.01;
    double burstBadToGoodProb = 0.1;
    double burstGoodBitErrorRate = 0.0;
    double burstBadBitErrorRate = 0.1;
    bool burstInBadState = false;
    can::CanErrorType injectedErrorType = can::CAN_ERR_BIT;
    bool localFaultOnly = false;
    std::set<int> errorFrameIndices;
    std::set<int> rxErrorFrameIndices;
    std::set<int> overloadFrameIndices;
    int overloadBurstCount = 1;
    int pendingOverloadBurst = 0;
    int txAttemptCount = 0;
    int rxStartCount = 0;
    int rxCompleteCount = 0;
    bool enableBitTimingCheck = false;
    int timeQuanta = 16;
    int propSeg = 5;
    int phaseSeg1 = 6;
    int phaseSeg2 = 4;
    int sjw = 2;
    double oscillatorTolerance = 0.0;
    bool sampleAlignedBrs = false;
    double fdDataSamplePoint = 0.75;
    simtime_t transceiverLoopDelay = SIMTIME_ZERO;
    bool enableTransmitterDelayCompensation = false;
    int fdSspOffset = -1;
    int xlSspOffset = -1;
    bool errorSignalling = true;
    bool injectFinalEofBit = false;
    bool injectPenultimateEofBit = false;
    cMessage *overloadBurstTimer = nullptr;

    static simsignal_t canDynamicStuffBitsSignal;
    static simsignal_t canFixedStuffBitsSignal;
    static simsignal_t canInjectedErrorTypeSignal;
    static simsignal_t canInjectedErrorBitPosSignal;

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    virtual ~CanPhy();
    bool evaluateFault(int nNomBits, int nDataBits, int& outBitPos, bool isTx);
    int sampleBurstFirstError(int totalBits);
    static FaultModel parseFaultModel(const char *str);
    static can::CanErrorType parseErrorType(const char *str);
    simtime_t getTxBitErrorOffset(const can::CanFrameBitstream& wire, bool xl) const;
    void sendOverloadSignal();
};

} // namespace physicallayer
} // namespace inet

#endif
