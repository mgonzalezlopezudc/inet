//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYDEMOAPP_H
#define __INET_FLEXRAYDEMOAPP_H

#include <array>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/linklayer/flexray/FlexRayCommandReq_m.h"

namespace inet::flexray {

class INET_API FlexRayDemoApp : public ApplicationBase
{
  protected:
    cMessage *bootTimer = nullptr;
    cMessage *runTimer = nullptr;
    cMessage *staticWriteTimer = nullptr;
    cMessage *dynamicWriteTimer = nullptr;
    simsignal_t runIssuedSignal;
    simsignal_t remoteWakeupChannelSignal;
    simsignal_t wakeupCompletedChannelSignal;
    std::array<simsignal_t, 2> receivedSignals;
    std::string attachedChannels;
    std::string wakeupChannels;
    size_t wakeupIndex = 0;
    unsigned awakeDrivers = 0;
    unsigned attachedDrivers = 0;
    uint8_t sequence = 0;
    bool configured = false;
    bool started = false;

    void initialize(int stage) override;
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void handleMessageWhenUp(cMessage *message) override;
    void handleMessageWhenDown(cMessage *message) override;
    void clearTimers();
    void wakeNextChannel();
    void maybeRun();
    void handleStatus(const FlexRayStatusInd& status);
    void issueCommand(FlexRayHostCommand command, int channel = 0);
    void writeBuffers(const char *channels, int slotId, int repetition);

  public:
    ~FlexRayDemoApp();
};

} // namespace inet::flexray

#endif
