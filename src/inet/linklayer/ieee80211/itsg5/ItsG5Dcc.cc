//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h"

#include <algorithm>

#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/ieee80211/itsg5/ItsG5LocalBusyRatio.h"
#include "inet/linklayer/ieee80211/itsg5/ItsG5TransmissionReq_m.h"
#include "inet/linklayer/ieee80211/mac/Ieee80211Frame_m.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Transmission.h"

namespace inet::ieee80211 {

using namespace physicallayer;

Define_Module(ItsG5Dcc);

const simsignal_t ItsG5Dcc::effectiveChannelBusyRatioSignal = registerSignal("effectiveChannelBusyRatio");
simsignal_t ItsG5Dcc::airtimeBudgetOverrunSignal = registerSignal("airtimeBudgetOverrun");

ItsG5Dcc::~ItsG5Dcc()
{
    if (radio)
        radio->unsubscribe(transmissionEndedSignal, this);
    if (localBusyRatio)
        localBusyRatio->unsubscribe(ItsG5LocalBusyRatio::localChannelBusyRatioSignal, this);
    if (globalBusyRatio)
        globalBusyRatio->unsubscribe("globalChannelBusyRatio", this);
}

void ItsG5Dcc::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        radio = getModuleFromPar<cModule>(par("radioModule"), this);
        radio->subscribe(transmissionEndedSignal, this);
        localBusyRatio = getModuleFromPar<cModule>(par("localBusyRatioModule"), this);
        localBusyRatio->subscribe(ItsG5LocalBusyRatio::localChannelBusyRatioSignal, this);
        if (!par("globalBusyRatioModule").stdstringValue().empty()) {
            globalBusyRatio = getModuleFromPar<cModule>(par("globalBusyRatioModule"), this);
            globalBusyRatio->subscribe("globalChannelBusyRatio", this);
        }
        WATCH_EXPR("admissionAvailable", isAvailable());
        WATCH_EXPR("localBusyRatio", localRatio);
        WATCH_EXPR("globalBusyRatio", globalRatio);
        WATCH_EXPR("offTime", isAvailable() ? getOffTime().str() : "unavailable");
        WATCH_EXPR("occupiedAirtimeInLastSecond", getOccupiedAirtimeSince(simTime() - airtimeWindow));
    }
}

void ItsG5Dcc::receiveSignal(cComponent *source, simsignal_t, double value, cObject *)
{
    Enter_Method_Silent();
    if (globalBusyRatio && source == globalBusyRatio.get())
        globalRatio = value;
    else
        localRatio = value;
    EV_DETAIL << "Updated DCC admission inputs localBusyRatio=" << localRatio << " globalBusyRatio=" << globalRatio
              << ", offTime=" << (isAvailable() ? getOffTime().str() + " s" : "unavailable") << "\n";
    emit(dataTransmissionAdmissionChangedSignal, true);
    emit(effectiveChannelBusyRatioSignal, getEffectiveChannelBusyRatio());
}

void ItsG5Dcc::receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *)
{
    Enter_Method_Silent();
    auto transmission = check_and_cast<const Ieee80211Transmission *>(value);
    auto now = simTime();
    while (!airtimeHistory.empty() && airtimeHistory.front().end <= now - airtimeWindow)
        airtimeHistory.pop_front();
    airtimeHistory.push_back({transmission->getStartTime(), now});
    auto packet = transmission->getPacket();
    auto phyHeader = Ieee80211Radio::peekIeee80211PhyHeaderAtFront(packet);
    auto header = packet->peekAt<Ieee80211MacHeader>(phyHeader->getChunkLength());
    if (dynamicPtrCast<const Ieee80211DataHeader>(header)) {
        lastDataEnd = now;
        const auto repetition = packet->findTag<ItsG5RepetitionTag>();
        if (!repetition || repetition->getCopyIndex() == 0)
            lastDataAirtime = SIMTIME_ZERO;
        lastDataAirtime += now - transmission->getStartTime();
    }
    else {
        auto occupied = getOccupiedAirtimeSince(now - airtimeWindow);
        if (occupied > airtimeBudget)
            emit(airtimeBudgetOverrunSignal, occupied - airtimeBudget);
    }
    emit(dataTransmissionAdmissionChangedSignal, true);
}

simtime_t ItsG5Dcc::getOccupiedAirtimeSince(simtime_t start) const
{
    simtime_t occupied;
    for (const auto& interval : airtimeHistory)
        occupied += std::max(SIMTIME_ZERO, interval.end - std::max(start, interval.start));
    return occupied;
}

simtime_t ItsG5Dcc::getOffTime() const
{
    // ETSI EN 303 797 V2.1.1, 4.6.2, Equations 6 and 7.
    constexpr double threshold = 0.62;
    const auto ratio = getEffectiveChannelBusyRatio();
    auto minimum = SimTime(25, SIMTIME_MS);
    if (ratio < threshold)
        return minimum;
    auto scaled = lastDataAirtime * (4000 * (ratio - threshold) / ratio - 1);
    return std::max(minimum, std::min(SimTime(1), scaled));
}

bool ItsG5Dcc::canEverAdmit(const DataTransmissionExchange& exchange) const
{
    if (exchange.dataAirtime > dataAirtimeLimit)
        return false;
    simtime_t projectedAirtime;
    for (const auto& interval : exchange.intervals)
        projectedAirtime += interval.end - interval.start;
    return projectedAirtime <= airtimeBudget;
}

simtime_t ItsG5Dcc::getEarliestStart(const DataTransmissionExchange& exchange, simtime_t now) const
{
    if (!isAvailable())
        return SimTime::getMaxTime();
    auto earliest = lastDataAirtime > 0 ? std::max(now, lastDataEnd + getOffTime()) : now;
    simtime_t projectedAirtime;
    // A window can gain at most as much as the local transmitter puts on air.
    // The projected maxima occur at the ends of the proposed local PPDUs.
    for (const auto& proposed : exchange.intervals) {
        projectedAirtime += proposed.end - proposed.start;
        auto cutoff = earliest + proposed.end - airtimeWindow;
        auto excess = getOccupiedAirtimeSince(cutoff) + projectedAirtime - airtimeBudget;
        if (excess <= 0)
            continue;
        for (const auto& actual : airtimeHistory) {
            auto start = std::max(cutoff, actual.start);
            auto remaining = actual.end - start;
            if (remaining <= 0)
                continue;
            if (remaining >= excess) {
                earliest += start - cutoff + excess;
                break;
            }
            excess -= remaining;
        }
    }
    return earliest;
}

} // namespace inet::ieee80211
