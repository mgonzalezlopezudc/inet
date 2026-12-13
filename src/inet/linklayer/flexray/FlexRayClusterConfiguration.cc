//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/flexray/FlexRayClusterConfiguration.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>

namespace inet::flexray {

Define_Module(FlexRayClusterConfiguration);

static const char *readText(const cXMLElement& element, const char *name, const char *defaultValue = nullptr)
{
    auto value = element.getAttribute(name);
    if (value == nullptr)
        value = defaultValue;
    if (value == nullptr || *value == '\0')
        throw cRuntimeError("Missing FlexRay attribute '%s' in %s", name, element.getSourceLocation());
    return value;
}

static int readInteger(const cXMLElement& element, const char *name, int min, int max, int defaultValue = -1)
{
    auto value = element.getAttribute(name);
    if (value == nullptr && defaultValue >= 0)
        return defaultValue;
    if (value == nullptr)
        value = readText(element, name);
    int parsed = 0;
    int base = 10;
    auto end = value + strlen(value);
    if (end - value > 2 && value[0] == '0' && value[1] == 'x') {
        value += 2;
        base = 16;
    }
    auto result = std::from_chars(value, end, parsed, base);
    if (result.ec != std::errc() || result.ptr != end || parsed < min || parsed > max)
        throw cRuntimeError("FlexRay %s must be between %d and %d in %s", name, min, max, element.getSourceLocation());
    return parsed;
}

static void requireMode(const cXMLElement& element, const char *name, const char *supported)
{
    if (strcmp(readText(element, name, supported), supported) != 0)
        throw cRuntimeError("FlexRay %s must be %s in this profile (%s)", name, supported, element.getSourceLocation());
}

static bool readBoolean(const cXMLElement& element, const char *name, bool defaultValue)
{
    std::string value = readText(element, name, defaultValue ? "true" : "false");
    if (value == "true")
        return true;
    if (value == "false")
        return false;
    throw cRuntimeError("FlexRay %s must be true or false in %s", name, element.getSourceLocation());
}

static void checkAttributes(const cXMLElement& element, std::initializer_list<std::string_view> supported)
{
    for (const auto& attribute : element.getAttributes()) {
        if (std::find(supported.begin(), supported.end(), attribute.first) == supported.end())
            throw cRuntimeError("Unsupported FlexRay attribute '%s' in %s", attribute.first.c_str(), element.getSourceLocation());
    }
}

static double readClockDeviation(const cXMLElement& cluster)
{
    const char *text = readText(cluster, "gClockDeviationMax", "0.0003");
    const char *end = text + strlen(text);
    double value = 0;
    auto result = std::from_chars(text, end, value);
    if (result.ec != std::errc() || result.ptr != end || !std::isfinite(value) || value < 0 || value > 0.0015)
        throw cRuntimeError("Invalid FlexRay gClockDeviationMax in %s", cluster.getSourceLocation());
    return value;
}

static FlexRayChannel readChannel(const cXMLElement& element)
{
    std::string channel = readText(element, "channel");
    if (channel == "A")
        return FlexRayChannel::A;
    if (channel == "B")
        return FlexRayChannel::B;
    throw cRuntimeError("FlexRay transmit channel must be A or B in %s", element.getSourceLocation());
}

void FlexRayClusterConfiguration::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto root = par("schedule").xmlValue();
        if (root == nullptr || strcmp(root->getTagName(), "cluster") != 0)
            throw cRuntimeError("FlexRay schedule requires a <cluster> root element");
        readSchedule(*root);
        validateSchedule();
    }
}

void FlexRayClusterConfiguration::readSchedule(const cXMLElement& cluster)
{
    checkAttributes(cluster, {"bitRate", "microtickNs", "macrotickNs", "synchronization", "clockCorrection",
        "gNumberOfStaticSlots", "gdStaticSlot", "gdActionPointOffset", "gPayloadLengthStatic", "gNumberOfMinislots",
        "gdMinislot", "gdMinislotActionPointOffset", "gdDynamicSlotIdlePhase", "gdSymbolWindow", "gdNIT",
        "gMacroPerCycle", "gCycleCountMax", "gdTSSTransmitter", "gSyncFrameIDCountMax", "gMaxWithoutClockCorrectionPassive",
        "gMaxWithoutClockCorrectionFatal", "gListenNoise", "gdWakeupTxActive", "gdWakeupTxIdle", "gdWakeupRxLow",
        "gdWakeupRxIdle", "gdWakeupRxWindow", "gColdstartAttempts", "gdCASRxLowMax", "gClockDeviationMax"});
    readInteger(cluster, "bitRate", 10000000, 10000000, 10000000);
    readInteger(cluster, "microtickNs", 25, 25, 25);
    readInteger(cluster, "macrotickNs", 1000, 1000, 1000);
    requireMode(cluster, "synchronization", "TT-D");
    requireMode(cluster, "clockCorrection", "internal");
    cycle.staticSlots = readInteger(cluster, "gNumberOfStaticSlots", 2, 1023, 85);
    cycle.staticSlot = readInteger(cluster, "gdStaticSlot", 2, 661, 35);
    cycle.actionPoint = readInteger(cluster, "gdActionPointOffset", 1, (cycle.staticSlot - 1) / 2, 4);
    cycle.staticPayloadWords = readInteger(cluster, "gPayloadLengthStatic", 0, 127, 8);
    cycle.minislots = readInteger(cluster, "gNumberOfMinislots", 0, 7988, 219);
    cycle.minislot = readInteger(cluster, "gdMinislot", 2, 63, 9);
    cycle.minislotActionPoint = readInteger(cluster, "gdMinislotActionPointOffset", 1, (cycle.minislot - 1) / 2, 4);
    cycle.dynamicIdlePhase = readInteger(cluster, "gdDynamicSlotIdlePhase", 0, 2, 1);
    cycle.symbolWindow = readInteger(cluster, "gdSymbolWindow", 0, 142, 40);
    cycle.networkIdleTime = readInteger(cluster, "gdNIT", 1, 805, 14);
    cycle.macroPerCycle = readInteger(cluster, "gMacroPerCycle", 8, 16000, 5000);
    cycle.cycleCountMax = readInteger(cluster, "gCycleCountMax", 7, 63, 63);
    cycle.tssBits = readInteger(cluster, "gdTSSTransmitter", 1, 15, 11);
    cycle.syncFrameIdCountMax = readInteger(cluster, "gSyncFrameIDCountMax", 2, 15, 15);
    cycle.maxWithoutClockCorrectionPassive = readInteger(cluster, "gMaxWithoutClockCorrectionPassive", 1, 15, 2);
    cycle.maxWithoutClockCorrectionFatal = readInteger(cluster, "gMaxWithoutClockCorrectionFatal",
            cycle.maxWithoutClockCorrectionPassive, 15, std::max(2, cycle.maxWithoutClockCorrectionPassive));
    cycle.listenNoise = readInteger(cluster, "gListenNoise", 2, 16, 2);
    cycle.wakeupTxActive = readInteger(cluster, "gdWakeupTxActive", 15, 60, 60);
    cycle.wakeupTxIdle = readInteger(cluster, "gdWakeupTxIdle", 45, 180, 180);
    cycle.wakeupRxLow = readInteger(cluster, "gdWakeupRxLow", 10, 59, 40);
    cycle.wakeupRxIdle = readInteger(cluster, "gdWakeupRxIdle", 10, 59, 40);
    cycle.wakeupRxWindow = readInteger(cluster, "gdWakeupRxWindow", 76, 485, 480);
    cycle.coldstartAttempts = readInteger(cluster, "gColdstartAttempts", 2, 31, 8);
    cycle.casRxLowMax = readInteger(cluster, "gdCASRxLowMax", 28, 254, 97);
    cycle.clockDeviationMax = readClockDeviation(cluster);

    for (auto element = cluster.getFirstChild(); element != nullptr; element = element->getNextSibling()) {
        if (strcmp(element->getTagName(), "node") != 0)
            throw cRuntimeError("Expected FlexRay <node> in %s", element->getSourceLocation());
        checkAttributes(*element, {"name", "channels", "pKeySlotID", "gdIgnoreAfterTx", "pLatestTx",
            "pDelayCompensationA", "pDelayCompensationB", "pDecodingCorrection", "pdAcceptedStartupRange",
            "pClusterDriftDamping", "pOffsetCorrectionStart", "pOffsetCorrectionOut", "pRateCorrectionOut",
            "pAllowHaltDueToClock", "pdListenTimeout", "pWakeupPattern", "pMacroInitialOffsetA", "pMacroInitialOffsetB",
            "pMicroInitialOffsetA", "pMicroInitialOffsetB", "pKeySlotOnlyEnabled", "pAllowPassiveToActive"});
        std::string name = readText(*element, "name");
        auto [it, inserted] = nodes.try_emplace(name);
        if (!inserted)
            throw cRuntimeError("Duplicate FlexRay node '%s'", name.c_str());
        auto& node = it->second;
        std::string channels = readText(*element, "channels");
        if (channels != "A" && channels != "B" && channels != "AB")
            throw cRuntimeError("FlexRay node '%s' channels must be A, B or AB", name.c_str());
        node.channels = {channels != "B", channels != "A"};
        node.keySlotId = readInteger(*element, "pKeySlotID", 0, cycle.staticSlots, 0);
        node.ignoreAfterTx = readInteger(*element, "gdIgnoreAfterTx", 0, 15, 7);
        node.latestTx = readInteger(*element, "pLatestTx", 0, 7988, std::min(cycle.minislots, 188));
        node.delayCompensation = {
            readInteger(*element, "pDelayCompensationA", 0, 200, 0),
            readInteger(*element, "pDelayCompensationB", 0, 200, 0)
        };
        // Full TSS propagation and ideal edge timing in the discrete-event PHY.
        node.decodingCorrection = readInteger(*element, "pDecodingCorrection", 0, 200, (cycle.tssBits + 2) * 4 + 3);
        node.acceptedStartupRange = readInteger(*element, "pdAcceptedStartupRange", 0, 1875, 281);
        node.driftDamping = readInteger(*element, "pClusterDriftDamping", 0, 20, 2);
        node.offsetCorrectionStart = readInteger(*element, "pOffsetCorrectionStart", 0, cycle.macroPerCycle - 1,
                std::max(cycle.getNetworkIdleStart(), cycle.macroPerCycle - 10));
        node.offsetCorrectionOut = readInteger(*element, "pOffsetCorrectionOut", 0, 16082,
                std::max(0, std::min(153, 38 * (cycle.macroPerCycle - node.offsetCorrectionStart))));
        node.rateCorrectionOut = readInteger(*element, "pRateCorrectionOut", 0, 3846, 121);
        node.allowHaltDueToClock = readBoolean(*element, "pAllowHaltDueToClock", true);
        node.listenTimeout = readInteger(*element, "pdListenTimeout", 1, 2000000, 400242);
        node.wakeupPattern = readInteger(*element, "pWakeupPattern", 2, 63, 14);
        for (int channel = 0; channel < 2; channel++) {
            const char *macroName = channel == 0 ? "pMacroInitialOffsetA" : "pMacroInitialOffsetB";
            const char *microName = channel == 0 ? "pMicroInitialOffsetA" : "pMicroInitialOffsetB";
            int compensation = node.decodingCorrection + node.delayCompensation[channel];
            node.macroInitialOffset[channel] = readInteger(*element, macroName, 1, cycle.staticSlot - 1,
                    cycle.actionPoint + (compensation + 39) / 40);
            node.microInitialOffset[channel] = readInteger(*element, microName, 0, 239,
                    std::max(0, 40 * (node.macroInitialOffset[channel] - cycle.actionPoint) - compensation));
        }
        requireMode(*element, "pKeySlotOnlyEnabled", "false");
        node.allowPassiveToActive = readInteger(*element, "pAllowPassiveToActive", 0, 31, 0);

        for (auto entry = element->getFirstChild(); entry != nullptr; entry = entry->getNextSibling()) {
            if (strcmp(entry->getTagName(), "transmit") != 0)
                throw cRuntimeError("Expected FlexRay <transmit> in %s", entry->getSourceLocation());
            checkAttributes(*entry, {"slotId", "channel", "cycleRepetition", "cycleOffset", "mode", "headerCrc", "payloadWords"});
            int slotId = readInteger(*entry, "slotId", 1, std::min(2047, cycle.staticSlots + cycle.minislots));
            auto channel = readChannel(*entry);
            if (!node.channels[static_cast<int>(channel)])
                throw cRuntimeError("FlexRay node '%s' transmit slot %d uses a disconnected channel", name.c_str(), slotId);
            int repetition = readInteger(*entry, "cycleRepetition", 1, 64, 1);
            const int repetitions[] = {1, 2, 4, 5, 8, 10, 16, 20, 32, 40, 50, 64};
            if (std::find(std::begin(repetitions), std::end(repetitions), repetition) == std::end(repetitions))
                throw cRuntimeError("Invalid FlexRay cycleRepetition %d in %s", repetition, entry->getSourceLocation());
            int offset = readInteger(*entry, "cycleOffset", 0, repetition - 1, 0);
            std::string mode = readText(*entry, "mode");
            if (mode != "continuous" && mode != "singleShot")
                throw cRuntimeError("FlexRay transmit mode must be continuous or singleShot in %s", entry->getSourceLocation());
            int payloadWords = slotId <= cycle.staticSlots ?
                readInteger(*entry, "payloadWords", cycle.staticPayloadWords, cycle.staticPayloadWords, cycle.staticPayloadWords) :
                readInteger(*entry, "payloadWords", 0, 127);
            int headerCrc = readInteger(*entry, "headerCrc", 0, 2047);
            node.transmit.push_back({{slotId, channel, repetition, offset}, static_cast<uint16_t>(headerCrc), payloadWords, mode == "singleShot"});
        }
    }
}

void FlexRayClusterConfiguration::validateSchedule() const
{
    // PS10 §§5.1.3–5.1.4 and B.4.42.
    if (cycle.getNetworkIdleStart() + cycle.networkIdleTime != cycle.macroPerCycle)
        throw cRuntimeError("FlexRay gMacroPerCycle does not match the configured segment extents");
    if (2 * cycle.actionPoint >= cycle.staticSlot || (cycle.minislots && 2 * cycle.minislotActionPoint >= cycle.minislot))
        throw cRuntimeError("FlexRay action point offset must be less than half its slot duration");
    // PS10 B.4.12, equation [21]. Require enough room for the nominal encoded frame.
    int staticFrameBits = cycle.tssBits + 1 + 10 * (8 + 2 * cycle.staticPayloadWords) + 2;
    int staticFrameDurationNs = 100 * staticFrameBits;
    int staticSlotRemainingNs = 1000 * (cycle.staticSlot - cycle.actionPoint);
    if (staticFrameDurationNs > staticSlotRemainingNs)
        throw cRuntimeError("FlexRay static frame duration %d ns exceeds the %d ns available after the static action point",
                staticFrameDurationNs, staticSlotRemainingNs);
    if (cycle.cycleCountMax % 2 == 0)
        throw cRuntimeError("FlexRay gCycleCountMax must be odd");
    if (nodes.empty())
        throw cRuntimeError("FlexRay schedule has no nodes");

    std::map<int, std::string> keySlotOwners;
    for (const auto& [name, node] : nodes) {
        int remaining = cycle.macroPerCycle - node.offsetCorrectionStart;
        if (node.offsetCorrectionStart < cycle.getNetworkIdleStart() ||
            node.offsetCorrectionOut + remaining >= remaining * (40 - (node.rateCorrectionOut + cycle.macroPerCycle - 1) / cycle.macroPerCycle))
            throw cRuntimeError("FlexRay pOffsetCorrectionStart or pOffsetCorrectionOut leaves insufficient network idle time for node '%s'", name.c_str());
        if (node.keySlotId != 0) {
            auto [it, inserted] = keySlotOwners.emplace(node.keySlotId, name);
            if (!inserted)
                throw cRuntimeError("FlexRay pKeySlotID %d has owners '%s' and '%s'", node.keySlotId, it->second.c_str(), name.c_str());
        }
    }
    std::map<std::tuple<FlexRayChannel, int, int>, std::string> owners;
    for (const auto& [name, node] : nodes) {
        for (const auto& entry : node.transmit) {
            const auto& key = entry.key;
            auto owner = keySlotOwners.find(key.slotId);
            if (owner != keySlotOwners.end() && owner->second != name)
                throw cRuntimeError("FlexRay slot %d assigned to '%s' is the key slot of '%s'", key.slotId, name.c_str(), owner->second.c_str());
            auto label = name + " repetition " + std::to_string(key.cycleRepetition) + " offset " + std::to_string(key.cycleOffset);
            for (int count = key.cycleOffset; count <= cycle.cycleCountMax; count += key.cycleRepetition) {
                auto [it, inserted] = owners.emplace(std::make_tuple(key.channel, key.slotId, count), label);
                if (!inserted)
                    throw cRuntimeError("FlexRay overlapping transmit assignments for slot %d channel %c cycle %d: '%s' and '%s'",
                            key.slotId, key.channel == FlexRayChannel::A ? 'A' : 'B', count, it->second.c_str(), label.c_str());
            }
        }
        if (node.keySlotId == 0)
            continue;
        for (int channel = 0; channel < 2; channel++) {
            if (!node.channels[channel])
                continue;
            for (int count = 0; count <= cycle.cycleCountMax; count++) {
                if (owners.find(std::make_tuple(static_cast<FlexRayChannel>(channel), node.keySlotId, count)) == owners.end())
                    throw cRuntimeError("FlexRay node '%s' has no key slot %d assignment on channel %c in cycle %d",
                            name.c_str(), node.keySlotId, 'A' + channel, count);
            }
        }
    }
}

const FlexRayNodeConfiguration& FlexRayClusterConfiguration::getNode(const char *name) const
{
    auto it = nodes.find(name);
    if (it == nodes.end())
        throw cRuntimeError("FlexRay schedule has no node named '%s'", name);
    return it->second;
}

} // namespace inet::flexray
