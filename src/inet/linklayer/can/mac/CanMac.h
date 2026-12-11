//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANMAC_H
#define __INET_CANMAC_H

#include <deque>
#include <map>
#include <utility>

#include "inet/linklayer/base/MacProtocolBase.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanTag_m.h"
#include "inet/linklayer/can/mac/CanAcceptanceFilter.h"
#include "inet/linklayer/contract/IMacProtocol.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"
#include "inet/queueing/contract/IActivePacketSink.h"

namespace inet {
namespace can {

class INET_API CanMac : public MacProtocolBase, public IMacProtocol, public queueing::IActivePacketSink
{
  protected:
    enum class MacTxState {
        IDLE,
        BIDDING,
        TRANSMITTING,
        WAITING_BUS_IDLE
    };

    enum class CanControllerCapability {
        CAN_CLASSIC = 0,
        CAN_FD_TOLERANT = 1,
        CAN_FD = 2,
        CAN_XL = 3
    };

    enum class LoopbackMode {
        NONE,
        INTERNAL,
        EXTERNAL
    };

    bps bitrate = bps(500000);
    int retransmissionLimit = -1;
    int transmissionErrors = 0;
    bool restrictedOperation = false;
    bool errorSignalling = true;
    bool protocolExceptionHandling = true;
    bool automaticBusOffRestart = true;
    bool busOffRestartRequested = false;
    bool reselectOnRetry = true;
    LoopbackMode loopbackMode = LoopbackMode::NONE;
    CanControllerCapability controllerCapability = CanControllerCapability::CAN_XL;
    bool listenOnlyMode = false;
    int rxBufferCapacity = 0;
    simtime_t rxDrainInterval = SIMTIME_ZERO;
    bool rxOverwriteOldest = false;
    CanAcceptanceFilter acceptanceFilter;

    MacTxState txState = MacTxState::IDLE;
    bool busBusy = false;
    long biddingQueuePacketId = -1;
    simtime_t currentFrameStartTime = SIMTIME_ZERO;
    int currentFrameAttempts = 0;
    std::map<long, std::pair<simtime_t, int>> txAttemptInfo;
    std::deque<Packet *> rxBuffer;
    cMessage *rxDrainTimer = nullptr;

    // ISO 11898-1:2024 Clause 8.1.4 error confinement state
    int tec = 0;
    int rec = 0;
    int busOffRecessiveSeqCount = 0;
    CanErrorState errorState = CAN_ERROR_ACTIVE;
    bool pendingSuspendTransmission = false;
    bool inSuspendTransmission = false;
    bool localRxErrorReported = false;
    bool currentTxRequestedEsi = false;
    cMessage *suspendTimer = nullptr;

    static simsignal_t canArbitrationLostSignal;
    static simsignal_t canArbitrationAttemptSignal;
    static simsignal_t canArbitrationWonSignal;
    static simsignal_t canTxDelaySignal;
    static simsignal_t canRetransmissionsSignal;
    static simsignal_t canPayloadBytesSentSignal;
    static simsignal_t canErrorStateChangedSignal;
    static simsignal_t canTecChangedSignal;
    static simsignal_t canRecChangedSignal;
    static simsignal_t canFrameDroppedSignal;
    static simsignal_t canTxAbortedSignal;
    static simsignal_t canRxBufferOverflowSignal;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void configureNetworkInterface() override;

    virtual void handleUpperPacket(Packet *packet) override;
    virtual void handleLowerMessage(cMessage *message) override;
    virtual void handleSelfMessage(cMessage *message) override;

    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void refreshDisplay() const override;

    void tryStartArbitration();
    void encapsulate(Packet *packet);
    void handleReceivedFrame(Packet *frame, bps rxBitrate, bool isLoopback = false);
    void sendSignalToPhy(physicallayer::CanSignalType type, Packet *encapsulated = nullptr);
    void sendPortConfig();
    Packet *pullBiddingPacketFromQueue();
    void clearRxBuffer();
    static CanControllerCapability parseControllerCapability(const char *str);
    static LoopbackMode parseLoopbackMode(const char *str);
    void finishFailedTransmission(const physicallayer::CanSignal& signal);
    void onTxError(bool isAckError, CanErrorType errorType, bool duringArbitration, bool dominantAfterErrorFlag);
    void onTxSuccess();
    void onRxError(bool dominantAfterErrorFlag = false);
    void onRxSuccess();
    void updateErrorState();

  public:
    CanMac();
    virtual ~CanMac();

    // IActivePacketSink:
    virtual queueing::IPassivePacketSource *getProvider(const cGate *gate) override;
    virtual void handleCanPullPacketChanged(const cGate *gate) override;
    virtual void handlePullPacketProcessed(Packet *packet, const cGate *gate, bool successful) override;
};

} // namespace can
} // namespace inet

#endif
