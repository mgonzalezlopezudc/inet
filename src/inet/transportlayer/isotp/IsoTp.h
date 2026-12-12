//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ISOTP_H
#define __INET_ISOTP_H

#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "inet/common/LayeredProtocolBase.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/transportlayer/isotp/common/IsoTpHeader_m.h"
#include "inet/transportlayer/contract/isotp/IsoTpTag_m.h"

namespace inet {
namespace isotp {

class INET_API IsoTp : public LayeredProtocolBase
{
  protected:
    enum class TxState { IDLE, WAIT_FC, SEND_CF };
    enum class RxState { IDLE, WAIT_CF };

    // Configuration
    can::CanFrameFormat frameFormat = can::CAN_CBFF;
    bool brs = false;
    uint32_t defaultTxCanId = 0x7E0;
    uint32_t defaultRxCanId = 0x7E8;
    int txDl = 8;
    bool extendedAddressing = false;
    uint8_t targetAddress = 0;
    bool paddingEnabled = true;
    uint8_t paddingByte = 0xCC;
    uint8_t blockSize = 0;
    uint8_t stMin = 0;
    int nWftMax = 3;
    uint32_t rxMaxBufferSize = 65535;
    int rxFcWaitCount = 0;
    simtime_t rxFcWaitInterval = SimTime(2, SIMTIME_MS);
    simtime_t nBsTimeout = SimTime(1, SIMTIME_S);
    simtime_t nCrTimeout = SimTime(1, SIMTIME_S);
    std::string interfaceName;
    int interfaceId = -1;

    // TX state
    TxState txState = TxState::IDLE;
    std::deque<Packet *> txPendingQueue;
    std::vector<uint8_t> txBuf;
    size_t txOffset = 0;
    uint32_t activeTxCanId = 0;
    uint32_t activeRxCanId = 0;
    bool activeTxExtAddr = false;
    uint8_t activeTxTargetAddr = 0;
    uint8_t txSn = 1;
    uint8_t txRemoteBs = 0;
    int txCfSentInBlock = 0;
    simtime_t txStMinDelay = SIMTIME_ZERO;
    int txWaitCount = 0;

    // RX state
    RxState rxState = RxState::IDLE;
    std::vector<uint8_t> rxBuf;
    uint32_t rxExpectedLen = 0;
    uint8_t rxExpectedSn = 1;
    int rxCfInBlock = 0;
    int rxPendingWaits = 0;
    uint32_t rxActiveCanId = 0;
    uint32_t rxReplyCanId = 0;

    // Timers (created in initialize, cancelled in stop/crash, deleted in dtor)
    cMessage *stMinTimer = nullptr;
    cMessage *nBsTimer = nullptr;
    cMessage *nCrTimer = nullptr;
    cMessage *rxWaitTimer = nullptr;

    static simsignal_t isotpErrorSignal;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual bool isInitializeStage(int stage) const override { return stage == INITSTAGE_TRANSPORT_LAYER; }
    virtual bool isModuleStartStage(int stage) const override { return stage == ModuleStartOperation::STAGE_TRANSPORT_LAYER; }
    virtual bool isModuleStopStage(int stage) const override { return stage == ModuleStopOperation::STAGE_TRANSPORT_LAYER; }
    virtual bool isUpperMessage(cMessage *message) const override;
    virtual bool isLowerMessage(cMessage *message) const override;

    virtual void handleUpperPacket(Packet *packet) override;
    virtual void handleLowerPacket(Packet *packet) override;
    virtual void handleSelfMessage(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

    void startNextTx(Packet *packet);
    void sendCanPdu(uint32_t canId, const Ptr<IsoTpHeader>& hdr, const std::vector<uint8_t>& data);
    void sendNextCf();
    void sendFlowControl(uint32_t canId, IsoTpFlowStatus fs);
    void handleIncomingSf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId);
    void handleIncomingFf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId);
    void handleIncomingCf(const Ptr<const IsoTpHeader>& hdr, const std::vector<uint8_t>& payload, uint32_t canId);
    void handleIncomingFc(const Ptr<const IsoTpHeader>& hdr, uint32_t canId);
    void deliverSdu(const std::vector<uint8_t>& data, uint32_t canId, bool extAddr, uint8_t ta);
    void reportError(IsoTpResult result, uint32_t canId);
    void resetTx(bool drainQueue = true);
    void clearTxQueue();
    void resetRx();
    int roundToValidCanLength(int rawLen) const;
    static simtime_t decodeStMin(uint8_t stMinByte);

  public:
    IsoTp() {}
    virtual ~IsoTp();
};

} // namespace isotp
} // namespace inet

#endif
