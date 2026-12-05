//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANAPP_H
#define __INET_CANAPP_H

#include "inet/applications/base/ApplicationBase.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"

namespace inet {
namespace can {

class INET_API CanApp : public ApplicationBase
{
  protected:
    CanFrameFormat frameFormat = CAN_CBFF;
    uint32_t canId = 0x100;
    bool rtr = false;
    bool brs = false;
    uint8_t vcid = 0;
    uint8_t sdt = 0;
    uint32_t af = 0;
    int payloadLength = 8;
    uint8_t fillByte = 0xAA;
    simtime_t startTime = SIMTIME_ZERO;
    simtime_t stopTime = -1;
    int sendCount = 0;
    int numSent = 0;
    int numReceived = 0;
    bool receiveEnabled = true;
    bool autoReplyRtr = false;
    bool useIsoTp = false;
    uint32_t isotpRxCanId = 0x7E8;
    bool isotpExtendedAddressing = false;
    uint8_t isotpTargetAddress = 0;
    std::string interfaceName;
    int interfaceId = -1;

    cMessage *sendTimer = nullptr;

    static simsignal_t packetSentSignal;
    static simsignal_t packetReceivedSignal;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *msg) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

    virtual void scheduleNextSend();
    virtual void sendCanFrame(bool overrideRtr, bool rtrVal);
    static CanFrameFormat parseFrameFormat(const char *str);

  public:
    CanApp() {}
    virtual ~CanApp();
};

} // namespace can
} // namespace inet

#endif
