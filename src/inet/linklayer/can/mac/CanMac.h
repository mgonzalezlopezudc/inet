//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANMAC_H
#define __INET_CANMAC_H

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

    bps bitrate = bps(500000);
    bool oneShotMode = false;
    CanAcceptanceFilter acceptanceFilter;

    MacTxState txState = MacTxState::IDLE;
    bool busBusy = false;

    // ISO 11898-1:2024 Clause 12 error confinement state
    int tec = 0;
    int rec = 0;
    CanErrorState errorState = CAN_ERROR_ACTIVE;
    bool inSuspendTransmission = false;
    cMessage *suspendTimer = nullptr;
    cMessage *busOffRecoveryTimer = nullptr;

    static simsignal_t canArbitrationLostSignal;
    static simsignal_t canErrorStateChangedSignal;
    static simsignal_t canTecChangedSignal;
    static simsignal_t canRecChangedSignal;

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

    virtual void tryStartArbitration();
    virtual void encapsulate(Packet *packet);
    virtual void handleReceivedFrame(Packet *frame, bps rxBitrate);
    virtual void sendSignalToPhy(physicallayer::CanSignalType type, Packet *encapsulated = nullptr);
    virtual void onTxError(bool isAckError);
    virtual void onTxSuccess();
    virtual void onRxError();
    virtual void onRxSuccess();
    virtual void updateErrorState();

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
