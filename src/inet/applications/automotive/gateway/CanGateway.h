//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANGATEWAY_H
#define __INET_CANGATEWAY_H

#include <map>
#include <string>

#include "inet/applications/flexray/FlexRayDemoApp.h"
#include "inet/common/Protocol.h"

namespace inet::automotive {

/// Register the experimental gateway EtherType in the active simulation.
INET_API const Protocol& getGatewayPayloadProtocol();

/// Formats the useful eight bytes, excluding any Ethernet padding, for replay.
INET_API std::string formatGatewayPayload(const Packet& packet);

class INET_API CanGateway : public flexray::FlexRayDemoApp
{
  protected:
    struct Route {
        int slotId;
        std::string channels;
        bool ethernet;
    };

    std::map<unsigned, Route> routes;
    cPacketQueue pending;
    cMessage *processingTimer = nullptr;
    simtime_t processingTime;
    int capacity = -1;
    simtime_t outageStart = -1;
    simtime_t outageEnd = -1;
    simsignal_t forwardedSignal = -1;
    simsignal_t rejectedSignal = -1;
    simsignal_t outageDroppedSignal = -1;
    simsignal_t overflowSignal = -1;
    simsignal_t ingressDelaySignal = -1;
    simsignal_t residenceTimeSignal = -1;

    void initialize(int stage) override;
    void parseRoutes();
    void handleStartOperation(LifecycleOperation *operation) override;
    void handleStopOperation(LifecycleOperation *operation) override;
    void handleCrashOperation(LifecycleOperation *operation) override;
    void handleMessageWhenUp(cMessage *message) override;
    void forwardPacket(Packet *packet);

  public:
    ~CanGateway() override;
};

} // namespace inet::automotive

#endif
