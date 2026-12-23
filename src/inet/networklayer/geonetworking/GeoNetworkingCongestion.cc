//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/networklayer/geonetworking/GeoNetworking.h"

#include <algorithm>
#include <numeric>

#include "inet/common/INETMath.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"
#include "inet/physicallayer/wireless/common/base/packetlevel/FlatTransmitterBase.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet {

namespace {

constexpr double triggerInterval = 0.1;
constexpr double reportLifetime = 1;
constexpr unsigned int targetPercent = 62;

}

void GeoNetworking::setCongestionEnabled(bool enabled)
{
    if (enabled == congestionEnabled)
        return;
    congestionEnabled = enabled;
    if (enabled) {
        if (!busyRatioSource || !transmitter)
            throw cRuntimeError("GeoNetworking congestion reporting needs radioModule and localBusyRatioModule");
        scheduleAfter(uniform(0, triggerInterval), congestionTimer);
    }
    else {
        cancelEvent(congestionTimer);
        for (auto& [node, entry] : locationEntries)
            entry.congestion.reset();
        previousLocalBusyRatio = std::numeric_limits<double>::quiet_NaN();
        oneHopBusyRatio = 0;
        emit(globalChannelBusyRatioSignal, previousLocalBusyRatio);
    }
}

void GeoNetworking::receiveSignal(cComponent *, simsignal_t, double value, cObject *)
{
    Enter_Method_Silent();
    localBusyRatio = value;
}

double GeoNetworking::selectHopBusyRatio(const std::vector<uint8_t>& values)
{
    // ETSI TS 103 836-4-2 V2.1.1, 5.3. Work in units of 1/255.
    uint8_t largest = 0;
    uint8_t second = 0;
    for (auto value : values) {
        if (value >= largest) {
            second = largest;
            largest = value;
        }
        else
            second = std::max(second, value);
    }
    const auto sum = std::accumulate(values.begin(), values.end(), uint64_t(0));
    return (100 * sum > targetPercent * 255 * values.size() ? largest : second) / 255.0;
}

void GeoNetworking::updateGlobalBusyRatio()
{
    removeExpiredLocations();
    std::vector<uint8_t> local;
    std::vector<uint8_t> oneHop;
    for (auto& [node, entry] : locationEntries) {
        if (entry.congestion && entry.congestion->expiry <= simTime())
            entry.congestion.reset();
        if (entry.congestion) {
            local.push_back(entry.congestion->localBusyRatio);
            oneHop.push_back(entry.congestion->oneHopBusyRatio);
        }
    }
    oneHopBusyRatio = selectHopBusyRatio(local);
    const auto global = std::isfinite(previousLocalBusyRatio) ?
        std::max({previousLocalBusyRatio, oneHopBusyRatio, selectHopBusyRatio(oneHop)}) : previousLocalBusyRatio;
    EV_DETAIL << "Updated GeoNetworking congestion estimate with " << local.size() << " neighbor reports"
              << ", previousLocalBusyRatio=" << previousLocalBusyRatio << ", oneHopBusyRatio=" << oneHopBusyRatio
              << ", globalBusyRatio=" << global << "\n";
    previousLocalBusyRatio = localBusyRatio;
    emit(globalChannelBusyRatioSignal, global);
    scheduleAfter(triggerInterval, congestionTimer);
}

uint32_t GeoNetworking::encodeCongestionReport() const
{
    // ETSI TS 103 836-4-2 V2.1.1, Table 3: power occupies the five
    // most significant bits of its octet. The antenna gain is unity.
    const auto power = math::mW2dBmW(transmitter->getPower().get<mW>());
    const auto eirp = static_cast<uint32_t>(std::lround(std::clamp(power, 0.0, 31.0)));
    const auto local = std::isfinite(localBusyRatio) ? static_cast<uint32_t>(std::floor(255 * localBusyRatio)) : 0;
    const auto oneHop = static_cast<uint32_t>(std::lround(255 * oneHopBusyRatio));
    return (local << 24) | (oneHop << 16) | (eirp << 11);
}

void GeoNetworking::storeCongestionReport(const Packet& packet, const GeoNetworkingLongPositionVector& source, uint32_t data)
{
    const auto power = packet.findTag<SignalPowerInd>();
    auto& report = locationEntries.at(source.address).congestion;
    report = CongestionReport {
        position->sample().timestamp, source.timestamp,
        power ? math::mW2dBmW(power->getPower().get<mW>()) : std::numeric_limits<double>::quiet_NaN(),
        static_cast<uint8_t>((data >> 11) & 31), static_cast<uint8_t>(data >> 24), static_cast<uint8_t>(data >> 16),
        simTime() + reportLifetime
    };
}

const GeoNetworking::CongestionReport *GeoNetworking::findCongestionReport(const MacAddress& node) const
{
    const auto it = locationEntries.find(node);
    if (it == locationEntries.end() || it->second.locationExpiry <= simTime())
        return nullptr;
    const auto& report = it->second.congestion;
    return report && report->expiry > simTime() ? &*report : nullptr;
}

} // namespace inet
