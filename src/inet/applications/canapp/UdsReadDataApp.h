// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_UDSREADDATAAPP_H
#define __INET_UDSREADDATAAPP_H

#include <cstdint>
#include <vector>
#include "inet/applications/base/ApplicationBase.h"

namespace inet {
namespace can {

class INET_API UdsReadDataApp : public ApplicationBase
{
  protected:
    cMessage *requestTimer = nullptr;
    int txCanId = 0;
    int rxCanId = 0;
    int dataIdentifier = 0;
    int valueByte = 0;
    bool server = false;
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    void sendPayload(const std::vector<uint8_t>& bytes);
  public:
    virtual ~UdsReadDataApp();
};

} // namespace can
} // namespace inet
#endif
