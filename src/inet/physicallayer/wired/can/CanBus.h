//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANBUS_H
#define __INET_CANBUS_H

#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"

namespace inet {
namespace physicallayer {

class INET_API CanBus : public SimpleModule
{
  protected:
    enum class BusPhase {
        IDLE,
        ARBITRATION,
        DATA,
        ERROR_OVERLOAD,
        IFS
    };

    BusPhase phase = BusPhase::IDLE;
    simtime_t phaseStartTime = SIMTIME_ZERO;
    simtime_t arbitrationWindow = SIMTIME_ZERO;
    bps nominalBitrate = bps(500000);

    bool enablePropagationDelay = false;
    double busLength = 0.0;
    double propagationSpeed = 2e8;
    bool reportArbitrationLossAtBitTime = false;
    bool anyBitTimingCheckEnabled = false;
    bool enableNominalSampling = false;
    bool enableAckTiming = false;
    bool enableReceiverTrailerSampling = false;

    struct AckPulse {
        simtime_t start;
        simtime_t end;
    };

    struct AckObservation {
        int port;
        simtime_t sampleTime;
        int sampleIndex = 0;
        int dominantSamples = 0;
        std::optional<can::CanErrorType> result;
    };

    enum class ReceiverTrailerAction { DELIVER, FORM_ERROR, OVERLOAD, PROTOCOL_EXCEPTION };

    struct ReceiverTrailerEvent {
        ReceiverTrailerAction action;
        int port;
        int64_t frameId;
        bps rate;
        CanSignal *delivery;
        bool reportDelivery;
    };

    struct PortTimingConfig {
        bool checkEnabled = false;
        bps nominalBitrate = bps(500000);
        bps fdDataBitrate = bps(2000000);
        bps xlDataBitrate = bps(10000000);
        double fdDataSamplePoint = 0.75;
        int timeQuanta = 16;
        int propSeg = 5;
        int phaseSeg1 = 6;
        int phaseSeg2 = 4;
        int sjw = 2;
        double oscillatorTolerance = 0.0;
    };

    std::vector<bool> portActive;
    std::vector<bool> portHasRxFaultSchedule;
    std::vector<int> portCapability;
    std::vector<bool> portListenOnly;
    std::vector<bool> portRestrictedOperation;
    std::vector<bool> portErrorSignalling;
    std::vector<bool> portProtocolExceptionHandling;
    std::vector<can::CanErrorState> portErrorState;
    std::vector<bool> portBusOffRestartRequested;
    std::vector<bool> portInProtocolException;
    std::vector<simtime_t> portRecessiveSince;
    std::vector<PortTimingConfig> portTiming;
    std::vector<double> portPositions;
    std::map<int, CanSignal *> pendingBids;

    std::vector<int> activeWinnerPorts;
    std::set<int> failedTransmitterPorts;
    std::multimap<simtime_t, int> pendingTransmitterBitErrors;
    std::set<int> erroredRxPorts;
    std::vector<AckPulse> ackPulses;
    std::map<cMessage *, ReceiverTrailerEvent> receiverTrailerEvents;
    std::vector<AckObservation> ackObservations;
    bool sampleReceiverTrailer = false;
    int consecutiveOverloadCount = 0;
    bool currentErrorIsOverload = false;
    int recessiveBitsAtIntermissionEnd = 11;
    CanSignal *activeFrame = nullptr;
    int64_t lastFinishedFrameId = -1;
    std::vector<int> pendingErrorDetectorPorts;
    can::CanErrorType pendingErrorType = can::CAN_ERR_NONE;
    bool pendingErrorActiveFlag = true;
    simtime_t errorFlagStartTime = SIMTIME_ZERO;
    simtime_t errorDominantEndTime = SIMTIME_ZERO;

    cMessage *arbTimer = nullptr;
    cMessage *ackSampleTimer = nullptr;
    cMessage *ackSlotTimer = nullptr;
    cMessage *frameEndTimer = nullptr;
    cMessage *receiveValidTimer = nullptr;
    cMessage *errorAbortTimer = nullptr;
    cMessage *transmitterBitErrorTimer = nullptr;
    cMessage *resXlErrorTimer = nullptr;
    cMessage *errorEndTimer = nullptr;
    cMessage *ifsTimer = nullptr;
    cMessage *idleRecessiveTimer = nullptr;
    std::vector<cMessage *> arbLostTimers;

    static simsignal_t packetReceivedSignal;
    static simsignal_t canBusArbitrationTimeSignal;
    static simsignal_t canBusDataTimeSignal;
    static simsignal_t canBusErrorTimeSignal;
    static simsignal_t canBusOverloadTimeSignal;
    static simsignal_t canBusIfsTimeSignal;
    static simsignal_t canBusNominalTimeSignal;
    static simsignal_t canBusDataRateTimeSignal;

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    virtual void refreshDisplay() const override;
    virtual ~CanBus();

    void setPhase(BusPhase nextPhase);
    void emitOccupancySplit(simtime_t dataPhaseDuration);

    void handleArbitrationBid(int portIdx, CanSignal *sig);
    void handlePortConfig(int portIdx, CanSignal *sig);
    void handleErrorOrOverloadSignal(int portIdx, CanSignal *sig);
    void resolveArbitration();
    void handleRecessiveResXl();
    void handleAckSample();
    void scheduleNextAckSample();
    bool handleTimedAckDecisions(bps rate, simtime_t bitTime);
    void scheduleNextTransmitterBitError();
    void handleTransmitterBitError();
    void retireTransmitter(int port, can::CanErrorType errorType);
    void abortTimedTransmission(bps rate, bool activeFlag, const std::vector<int>& detectors,
        const std::vector<int>& ackErrors = {});
    bool isAckDominantAt(simtime_t time, int observer) const;
    void handleAckSlot();
    void finishUnacknowledgedFrame(simtime_t bitTime);
    void scheduleXlAckValidation(simtime_t eofEnd);
    void scheduleReceiverTrailer(bool acknowledged, simtime_t eofEnd, simtime_t nominalBitTime);
    void scheduleReceiverTrailerEvent(int port, ReceiverTrailerAction action, simtime_t at, simtime_t eofEnd);
    void handleReceiverTrailerEvent(cMessage *timer, const ReceiverTrailerEvent& event);
    void cancelReceiverTrailerEvents(int port = -1);
    void deliverDataFrame();
    void finishDataFrame();
    void startErrorOrOverload(bool isOverload, bool activeFlag, bps bitrate,
        can::CanErrorType errorType = can::CAN_ERR_NONE,
        const std::vector<int>& detectors = {},
        bool duringArbitration = false,
        bool dominantAfterErrorFlag = false,
        const std::vector<int>& ackErrorPorts = {});
    void finishErrorOrOverload();
    void startIfs(simtime_t ifsDuration);
    void finishIfs();
    void sendControlToPort(int portIdx, CanSignalType type);
    void sendErrorControlToPort(int portIdx, CanSignalType type, can::CanErrorType errorType, bool isDetector, bool activeFlag, bool duringArbitration = false, bool dominantAfterErrorFlag = false);
    void broadcastControl(CanSignalType type, int excludePort = -1);
    bool isEligibleAckReceiver(int port) const;
    bool hasEligibleAckReceiver() const;
    bool isFormatCompatible(int capability, can::CanFrameFormat fmt) const;
    bool isActiveWinner(int portIdx) const;
    bool isIntegratingPort(int port) const;
    void startPortIntegration(int port);
    void notifyIntegratingPorts();
    void armIdleRecessiveTimerIfNeeded();
    void cancelPendingArbLostTimers();
    double getPairPropagationDistance(int portA, int portB) const;
    void clearPendingBids();
};

} // namespace physicallayer
} // namespace inet

#endif
