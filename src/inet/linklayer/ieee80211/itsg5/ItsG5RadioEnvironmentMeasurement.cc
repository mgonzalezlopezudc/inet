//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/itsg5/ItsG5RadioEnvironmentMeasurement.h"

#include "inet/common/ModuleAccess.h"
#include "inet/linklayer/ieee80211/itsg5/ItsG5LocalBusyRatio.h"

namespace inet::ieee80211 {

using namespace physicallayer;

Define_Module(ItsG5RadioEnvironmentMeasurement);

simsignal_t ItsG5RadioEnvironmentMeasurement::channelBusyPercentageSignal = registerSignal("channelBusyPercentage");

ItsG5RadioEnvironmentMeasurement::~ItsG5RadioEnvironmentMeasurement()
{
    if (radio) {
        radio->unsubscribe(IRadio::radioModeChangedSignal, this);
        radio->unsubscribe(IRadio::receptionStateChangedSignal, this);
        radio->unsubscribe(IRadio::transmissionStateChangedSignal, this);
    }
    cancelAndDelete(windowTimer);
}

void ItsG5RadioEnvironmentMeasurement::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LAST) {
        radio = getModuleFromPar<Ieee80211Radio>(par("radioModule"), this);
        windowTimer = new cMessage("radioEnvironmentMeasurementWindow");
        radio->subscribe(IRadio::radioModeChangedSignal, this);
        radio->subscribe(IRadio::receptionStateChangedSignal, this);
        radio->subscribe(IRadio::transmissionStateChangedSignal, this);
        updateObservation();
        WATCH_EXPR("measurementWindowEnd", windowTimer->isScheduled() ? windowTimer->getArrivalTime().str() : "unscheduled");
        WATCH_EXPR("busyTimeInCurrentWindow", windowTimer->isScheduled() ?
                (busyTime + (busy ? simTime() - lastUpdate : SIMTIME_ZERO)).str() : "unavailable");
    }
}

void ItsG5RadioEnvironmentMeasurement::accumulateBusyTime()
{
    const auto now = simTime();
    if (busy)
        busyTime += now - lastUpdate;
    lastUpdate = now;
}

void ItsG5RadioEnvironmentMeasurement::updateObservation()
{
    auto mode = radio->getRadioMode();
    if (mode == IRadio::RADIO_MODE_OFF || mode == IRadio::RADIO_MODE_SLEEP) {
        if (windowTimer->isScheduled()) {
            cancelEvent(windowTimer);
            emit(ItsG5LocalBusyRatio::localChannelBusyRatioSignal, NaN);
        }
        return;
    }
    if (!windowTimer->isScheduled()) {
        lastUpdate = simTime();
        busyTime = SIMTIME_ZERO;
        scheduleAfter(measurementPeriod, windowTimer);
    }
    accumulateBusyTime();
    // IEEE Std 802.11-2024, 6.5.27 and 31.6. Local transmission and a busy
    // clear-channel assessment are two contributions to the same interval.
    auto receptionState = radio->getReceptionState();
    busy = radio->getTransmissionState() == IRadio::TRANSMISSION_STATE_TRANSMITTING ||
        receptionState == IRadio::RECEPTION_STATE_BUSY || receptionState == IRadio::RECEPTION_STATE_RECEIVING;
}

void ItsG5RadioEnvironmentMeasurement::handleMessage(cMessage *message)
{
    ASSERT(message == windowTimer);
    accumulateBusyTime();
    // A one-ms quantum is one whole percent in the configured 100-ms window.
    auto percentage = busyTime.inUnit(SIMTIME_MS);
    scheduleAfter(measurementPeriod, windowTimer);
    busyTime = SIMTIME_ZERO;
    emit(channelBusyPercentageSignal, static_cast<intval_t>(percentage));
    emit(ItsG5LocalBusyRatio::localChannelBusyRatioSignal, percentage / 100.0);
}

void ItsG5RadioEnvironmentMeasurement::receiveSignal(cComponent *, simsignal_t, intval_t, cObject *)
{
    Enter_Method_Silent();
    updateObservation();
}

} // namespace inet::ieee80211
