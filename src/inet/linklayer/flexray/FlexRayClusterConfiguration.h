//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYCLUSTERCONFIGURATION_H
#define __INET_FLEXRAYCLUSTERCONFIGURATION_H

#include <array>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/flexray/FlexRayFrameSerializer.h"

namespace inet::flexray {

struct FlexRayBufferKey
{
    int slotId;
    FlexRayChannel channel;
    int cycleRepetition;
    int cycleOffset;

    bool operator<(const FlexRayBufferKey& other) const
    {
        return std::tie(slotId, channel, cycleRepetition, cycleOffset) <
            std::tie(other.slotId, other.channel, other.cycleRepetition, other.cycleOffset);
    }

    bool matchesCycle(int cycle) const { return cycle % cycleRepetition == cycleOffset; }
};

struct FlexRayTransmitConfiguration
{
    FlexRayBufferKey key;
    uint16_t headerCrc;
    int payloadWords;
    bool singleShot;
};

struct FlexRayNodeConfiguration
{
    std::array<bool, 2> channels;
    int keySlotId;
    int ignoreAfterTx;
    int latestTx;
    std::array<int, 2> delayCompensation;
    int decodingCorrection;
    int acceptedStartupRange;
    int driftDamping;
    int offsetCorrectionStart;
    int offsetCorrectionOut;
    int rateCorrectionOut;
    bool allowHaltDueToClock;
    int allowPassiveToActive;
    int listenTimeout;
    int wakeupPattern;
    std::array<int, 2> macroInitialOffset;
    std::array<int, 2> microInitialOffset;
    std::vector<FlexRayTransmitConfiguration> transmit;
};

struct FlexRayCycleConfiguration
{
    int staticSlots;
    int staticSlot;
    int actionPoint;
    int staticPayloadWords;
    int minislots;
    int minislot;
    int minislotActionPoint;
    int dynamicIdlePhase;
    int symbolWindow;
    int networkIdleTime;
    int macroPerCycle;
    int cycleCountMax;
    int tssBits;
    int syncFrameIdCountMax;
    int maxWithoutClockCorrectionPassive;
    int maxWithoutClockCorrectionFatal;
    int listenNoise;
    int wakeupTxActive;
    int wakeupTxIdle;
    int wakeupRxLow;
    int wakeupRxIdle;
    int wakeupRxWindow;
    int coldstartAttempts;
    int casRxLowMax;
    double clockDeviationMax;

    int getStaticEnd() const { return staticSlots * staticSlot; }
    int getDynamicStart() const { return getStaticEnd() + (minislots ? std::max(0, actionPoint - minislotActionPoint) : 0); }
    int getSymbolWindowStart() const { return getDynamicStart() + minislots * minislot; }
    int getNetworkIdleStart() const { return getSymbolWindowStart() + symbolWindow; }
};

class INET_API FlexRayClusterConfiguration : public SimpleModule
{
  protected:
    FlexRayCycleConfiguration cycle;
    std::map<std::string, FlexRayNodeConfiguration> nodes;

    void initialize(int stage) override;
    void readSchedule(const cXMLElement& cluster);
    void validateSchedule() const;

  public:
    const FlexRayCycleConfiguration& getCycle() const { return cycle; }
    const FlexRayNodeConfiguration& getNode(const char *name) const;
};

} // namespace inet::flexray

#endif
