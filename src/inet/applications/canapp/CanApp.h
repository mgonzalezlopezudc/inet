//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANAPP_H
#define __INET_CANAPP_H

#include <cstdint>
#include <set>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/clock/ClockUserModuleMixin.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/networklayer/common/NetworkInterface.h"
#include "inet/networklayer/contract/IInterfaceTable.h"

namespace inet {

extern template class ClockUserModuleMixin<ApplicationBase>;

namespace can {

class INET_API CanApp : public ClockUserModuleMixin<ApplicationBase>
{
  protected:
    enum class TrafficMode {
        PERIODIC,
        SPORADIC
    };

    enum class PayloadPattern {
        CONSTANT,
        ALTERNATING,
        WORST_CASE_STUFFING,
        COUNTER,
        PRBS
    };

    CanFrameFormat frameFormat = CAN_CBFF;
    uint32_t canId = 0x100;
    bool rtr = false;
    bool brs = false;
    bool sec = false;
    uint8_t vcid = 0;
    uint8_t sdt = 0;
    uint32_t af = 0;
    int payloadLength = 8;
    uint8_t fillByte = 0xAA;
    PayloadPattern payloadPattern = PayloadPattern::CONSTANT;
    bool includeFreshnessCounter = false;
    int explicitDlc = -1;
    TrafficMode trafficMode = TrafficMode::PERIODIC;
    clocktime_t startTime = -1;
    clocktime_t stopTime = -1;
    clocktime_t minInterArrivalTime = 0;
    simtime_t deadline = -1;
    clocktime_t rtrReplyDelay = 0;
    clocktime_t nextPeriodicBaseTime = 0;
    int sendCount = 0;
    int numSent = 0;
    int numReceived = 0;
    uint16_t prbsState = 0xACE1U;
    bool receiveEnabled = true;
    bool autoReplyRtr = false;
    bool useIsoTp = false;
    uint32_t isotpRxCanId = 0x7E8;
    bool isotpExtendedAddressing = false;
    uint8_t isotpTargetAddress = 0;
    std::string interfaceName;
    int interfaceId = -1;

    ClockEvent *sendTimer = nullptr;
    std::set<ClockEvent *> pendingRtrTimers;

    static simsignal_t packetSentSignal;
    static simsignal_t packetReceivedSignal;
    static simsignal_t canDeadlineMissedSignal;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *msg) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;

    virtual void scheduleNextSend();
    virtual void sendCanFrame(bool overrideRtr, bool rtrVal, int overrideLen = -1, int overrideDlc = -1, int overrideFormat = -1);
    virtual std::vector<uint8_t> buildPayloadBytes(uint16_t len, CanFrameFormat fmt, uint16_t dlc);
    virtual void cancelPendingRtrTimers();
    static CanFrameFormat parseFrameFormat(const char *str);
    static PayloadPattern parsePayloadPattern(const char *str);
    static TrafficMode parseTrafficMode(const char *str);

  public:
    CanApp() {}
    virtual ~CanApp();
};

} // namespace can
} // namespace inet

#endif
