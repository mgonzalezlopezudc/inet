//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/itsg5/ItsG5LocalBusyRatio.h"

#include <algorithm>

#include "inet/common/INETMath.h"
#include "inet/common/ModuleAccess.h"
#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Transmission.h"

namespace inet::ieee80211 {

using namespace physicallayer;

Define_Module(ItsG5LocalBusyRatio);

simsignal_t ItsG5LocalBusyRatio::localChannelBusyRatioSignal = registerSignal("localChannelBusyRatio");

// ETSI EN 303 797 V2.1.1, 4.6.2: a strict received-power threshold.
static const W busyPowerThreshold = mW(math::dBmW2mW(-85));

ItsG5LocalBusyRatio::~ItsG5LocalBusyRatio()
{
    if (radio)
        radio->unsubscribe(IRadio::radioModeChangedSignal, this);
    if (medium)
        medium->unsubscribe(IRadioMedium::signalArrivalStartedSignal, this);
    cancelAndDelete(windowTimer);
}

void ItsG5LocalBusyRatio::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LAST) {
        radio = getModuleFromPar<Ieee80211Radio>(par("radioModule"), this);
        medium = check_and_cast<cModule *>(const_cast<IRadioMedium *>(radio->getMedium()));
        if (medium->par("signalAnalogRepresentation").stdstringValue() != "scalar" ||
            !medium->par("rangeFilter").stdstringValue().empty() || medium->par("listeningFilter").boolValue() ||
            medium->par("macAddressFilter").boolValue() || medium->par("radioModeFilter").boolValue())
            throw cRuntimeError("ITS-G5 profile 1 channel measurement requires a scalar medium with arrival filters disabled");
        centerFrequency = radio->getChannel()->getCenterFrequency();
        windowTimer = new cMessage("measurementWindow");
        radio->subscribe(IRadio::radioModeChangedSignal, this);
        medium->subscribe(IRadioMedium::signalArrivalStartedSignal, this);
        updateObservation();
        WATCH_EXPR("numBusyIntervals", busyIntervals.size());
        WATCH_EXPR("measurementWindowEnd", windowTimer->isScheduled() ? windowTimer->getArrivalTime().str() : "unscheduled");
    }
}

void ItsG5LocalBusyRatio::discardIntervalsEndingBy(simtime_t time)
{
    while (!busyIntervals.empty() && busyIntervals.front().end <= time)
        busyIntervals.pop_front();
}

void ItsG5LocalBusyRatio::updateObservation()
{
    auto mode = radio->getRadioMode();
    if (mode == IRadio::RADIO_MODE_OFF || mode == IRadio::RADIO_MODE_SLEEP) {
        if (windowTimer->isScheduled()) {
            cancelEvent(windowTimer);
            emit(localChannelBusyRatioSignal, NaN);
        }
    }
    else if (!windowTimer->isScheduled()) {
        windowStart = simTime();
        discardIntervalsEndingBy(windowStart);
        scheduleAt(windowStart + measurementPeriod, windowTimer);
    }
}

void ItsG5LocalBusyRatio::handleMessage(cMessage *message)
{
    ASSERT(message == windowTimer);
    auto windowEnd = simTime();
    simtime_t busyTime;
    for (const auto& interval : busyIntervals)
        busyTime += std::min(windowEnd, interval.end) - std::max(windowStart, interval.start);
    discardIntervalsEndingBy(windowEnd);
    windowStart = windowEnd;
    scheduleAt(windowStart + measurementPeriod, windowTimer);
    emit(localChannelBusyRatioSignal, busyTime / measurementPeriod);
}

void ItsG5LocalBusyRatio::receiveSignal(cComponent *, simsignal_t, intval_t, cObject *)
{
    Enter_Method_Silent();
    updateObservation();
}

void ItsG5LocalBusyRatio::receiveSignal(cComponent *, simsignal_t, cObject *value, cObject *)
{
    auto reception = check_and_cast<const IReception *>(value);
    if (reception->getReceiverRadio() != radio.get())
        return;
    Enter_Method_Silent();
    if (!dynamic_cast<const Ieee80211Transmission *>(reception->getTransmission()))
        return;
    auto analog = check_and_cast<const ScalarReceptionAnalogModel *>(reception->getAnalogModel());
    if (analog->getCenterFrequency() != centerFrequency || analog->getBandwidth() != MHz(10) ||
        !(analog->getPower() > busyPowerThreshold))
        return;

    // Arrivals are observed in time order even during local transmission. The
    // scalar model supplies one received power for the full arrival interval.
    auto start = simTime();
    auto end = reception->getEndTime();
    if (end <= start)
        return;
    if (!windowTimer->isScheduled())
        discardIntervalsEndingBy(start);
    if (!busyIntervals.empty() && start <= busyIntervals.back().end)
        busyIntervals.back().end = std::max(busyIntervals.back().end, end);
    else
        busyIntervals.push_back({start, end});
}

} // namespace inet::ieee80211
