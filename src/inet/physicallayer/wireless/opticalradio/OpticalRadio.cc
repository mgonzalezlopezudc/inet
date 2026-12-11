// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/opticalradio/OpticalRadio.h"

#include <algorithm>

#include "inet/physicallayer/wireless/opticalradio/OpticalRadioMedium.h"
#include "inet/physicallayer/wireless/opticalradio/OpticalReceiver.h"

namespace inet::physicallayer {

Define_Module(OpticalRadio);

void OpticalRadio::initialize(int stage)
{
    GenericRadio::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        if (!dynamic_cast<OpticalRadioMedium *>(medium.get()) || !dynamic_cast<const OpticalReceiver *>(receiver)) {
            mediumModuleId = -1;
            throw cRuntimeError("Optical radio requires its paired optical receiver and medium");
        }
        if (par("initialRadioMode").stdstringValue() == "transceiver")
            throw cRuntimeError("Optical radio operates in half-duplex modes");
    }
}

void OpticalRadio::setRadioMode(RadioMode newRadioMode)
{
    if (newRadioMode == RADIO_MODE_TRANSCEIVER)
        throw cRuntimeError("Optical radio operates in half-duplex modes");
    GenericRadio::setRadioMode(newRadioMode);
}

void OpticalRadio::endReception(cMessage *timer)
{
    auto signal = check_and_cast<WirelessSignal *>(timer->getControlInfo());
    const bool attempted = std::find(attemptedReceptionTimers.begin(), attemptedReceptionTimers.end(), timer) != attemptedReceptionTimers.end();
    if (attempted && isReceiverMode(radioMode) && signal->getArrival()->getEndTime() == simTime()) {
        auto opticalMedium = check_and_cast<OpticalRadioMedium *>(medium.get());
        if (!opticalMedium->completeReception(this, signal))
            abortReception(timer);
    }
    GenericRadio::endReception(timer);
}

} // namespace inet::physicallayer
