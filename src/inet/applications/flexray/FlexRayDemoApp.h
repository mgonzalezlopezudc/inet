//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYDEMOAPP_H
#define __INET_FLEXRAYDEMOAPP_H

#include <array>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/flexray/FlexRayApplicationEvent.h"
#include "inet/applications/flexray/FlexRayApplicationIdentity.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/flexray/FlexRayClusterConfiguration.h"
#include "inet/linklayer/flexray/FlexRayCommandReq_m.h"
#include "inet/linklayer/flexray/FlexRayReq_m.h"

namespace inet::flexray {

class INET_API FlexRayDemoApp : public ApplicationBase
{
  protected:
    enum class PayloadFormat {
        COUNTER,
        IDENTIFIED
    };

    enum class ReceptionPolicy {
        INDEPENDENT,
        LATEST_VALUE
    };

    struct ConfiguredStream {
        uint32_t id = 0;
        int slotId = 0;
        std::string channels;
        int payloadBytes = 0;
        PayloadFormat payloadFormat = PayloadFormat::COUNTER;
        int cycleRepetition = 1;
        int cycleOffset = 0;
        bool sporadic = false;
        simtime_t period = SIMTIME_ZERO;
        simtime_t minimumInterarrival = SIMTIME_ZERO;
        simtime_t maximumAdditionalDelay = SIMTIME_ZERO;
        simtime_t phase = SIMTIME_ZERO;
        uint16_t counter = 0;
        uint64_t nextSequence = 0;
        cMessage *timer = nullptr;
    };

    struct ReceptionConfig {
        uint32_t id = 0;
        int slotId = 0;
        std::string channels;
        PayloadFormat payloadFormat = PayloadFormat::IDENTIFIED;
        int payloadBytes = 0;
        ReceptionPolicy receptionPolicy = ReceptionPolicy::INDEPENDENT;
    };

    struct ReceptionMapping {
        uint32_t streamId = 0;
        int payloadBytes = 0;
        ReceptionPolicy receptionPolicy = ReceptionPolicy::INDEPENDENT;
    };

    ModuleRefByPar<FlexRayClusterConfiguration> configuration;
    std::deque<ConfiguredStream> streams;
    std::vector<ReceptionConfig> receptionConfigs;
    std::map<std::pair<int, int>, ReceptionMapping> receptionMap;
    std::map<uint32_t, std::optional<uint32_t>> highestSequenceByStream;
    int staticSlots = 0;
    cMessage *bootTimer = nullptr;
    cMessage *runTimer = nullptr;
    cMessage *staticWriteTimer = nullptr;
    cMessage *dynamicWriteTimer = nullptr;
    simsignal_t runIssuedSignal;
    simsignal_t remoteWakeupChannelSignal;
    simsignal_t wakeupCompletedChannelSignal;
    std::array<simsignal_t, 2> receivedSignals;
    simsignal_t applicationEventSignal = -1;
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
    void parseTrafficConfiguration();
    void parseReceptionConfiguration();
    void validateTrafficConfiguration();
    void validateReceptionConfiguration();
    void handleReceivedPayload(Packet& packet, const FlexRayInd& indication);
    virtual void onIdentifiedAccepted(uint32_t streamId, uint32_t sequence, int channel, int usefulBytes);
    virtual void onIdentifiedRejected(const char *reason, std::optional<uint32_t> streamId,
            std::optional<uint32_t> sequence, int channel);
    void writeStream(ConfiguredStream& stream);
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
