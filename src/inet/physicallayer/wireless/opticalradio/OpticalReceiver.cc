// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/opticalradio/OpticalReceiver.h"

#include <algorithm>
#include <cmath>

#include "inet/physicallayer/wireless/common/analogmodel/scalar/ScalarReceptionAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IInterference.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/BandListening.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ListeningDecision.h"

namespace inet::physicallayer {

Define_Module(OpticalReceiver);

void OpticalReceiver::initialize(int stage)
{
    GenericReceiver::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        sensitivity = W(par("sensitivity"));
        if (!std::isfinite(sensitivity.get()) || sensitivity.get() < 0)
            throw cRuntimeError("Optical sensitivity must be finite and nonnegative");
    }
}

W OpticalReceiver::getReceivedPower(const IReception *reception)
{
    return check_and_cast<const ScalarReceptionAnalogModel *>(reception->getAnalogModel())->getPower();
}

bool OpticalReceiver::matchesBand(const IListening *listening, const IReception *reception) const
{
    const auto band = check_and_cast<const BandListening *>(listening);
    const auto analog = check_and_cast<const ScalarReceptionAnalogModel *>(reception->getAnalogModel());
    return analog->getCenterFrequency() == band->getCenterFrequency() && analog->getBandwidth() == band->getBandwidth();
}

bool OpticalReceiver::canDecode(W receivedPower) const
{
    return std::isfinite(receivedPower.get()) && receivedPower > W(0) && receivedPower >= sensitivity;
}

bool OpticalReceiver::computeIsReceptionPossible(const IListening *listening, const IReception *reception,
        IRadioSignal::SignalPart part) const
{
    return part == IRadioSignal::SIGNAL_PART_WHOLE && matchesBand(listening, reception);
}

bool OpticalReceiver::computeIsReceptionAttempted(const IListening *listening, const IReception *reception,
        IRadioSignal::SignalPart part, const IInterference *interference) const
{
    return computeIsReceptionPossible(listening, reception, part);
}

const IListeningDecision *OpticalReceiver::computeListeningDecision(const IListening *listening,
        const IInterference *interference) const
{
    const auto candidates = interference->getInterferingReceptions();
    const bool busy = std::any_of(candidates->begin(), candidates->end(), [&](const IReception *candidate) {
        return matchesBand(listening, candidate) && getReceivedPower(candidate) > W(0);
    });
    return new ListeningDecision(listening, busy);
}

} // namespace inet::physicallayer
