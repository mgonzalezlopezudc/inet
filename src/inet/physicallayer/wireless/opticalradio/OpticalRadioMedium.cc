// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/opticalradio/OpticalRadioMedium.h"

#include <algorithm>
#include <memory>

#include "inet/common/ProtocolTag_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionDecision.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionResult.h"
#include "inet/physicallayer/wireless/optical/OpticalPathLoss.h"
#include "inet/physicallayer/wireless/opticalradio/OpticalRadio.h"
#include "inet/physicallayer/wireless/opticalradio/OpticalReceiver.h"

namespace inet::physicallayer {

Define_Module(OpticalRadioMedium);

static const simsignal_t opticalReceptionDispositionSignal = cComponent::registerSignal("opticalReceptionDisposition");

void OpticalRadioMedium::addRadio(const IRadio *radio)
{
    if (!dynamic_cast<const OpticalRadio *>(radio))
        throw cRuntimeError("Optical medium accepts only paired optical radios");
    RadioMedium::addRadio(radio);
}

bool OpticalRadioMedium::completeReception(const IRadio *radio, const IWirelessSignal *signal)
{
    const auto transmission = signal->getTransmission();
    const auto listening = signal->getListening();
    const auto reception = getReception(radio, transmission);
    const auto receiver = check_and_cast<const OpticalReceiver *>(radio->getReceiver());
    const auto power = OpticalReceiver::getReceivedPower(reception);
    const auto part = IRadioSignal::SIGNAL_PART_WHOLE;
    if (communicationCache->getCachedReceptionDecision(radio, transmission, part))
        throw cRuntimeError("Optical reception was completed more than once");

    // At frame end the medium's interval cache includes later arrivals that already started.
    bool overlap = false;
    if (power > W(0)) {
        const std::unique_ptr<const std::vector<const IReception *>> candidates(computeInterferingReceptions(reception));
        overlap = std::any_of(candidates->begin(), candidates->end(), [&](const IReception *candidate) {
            return receiver->matchesBand(listening, candidate) && OpticalReceiver::getReceivedPower(candidate) > W(0);
        });
    }
    const bool aboveThreshold = receiver->canDecode(power);
    const bool success = !overlap && aboveThreshold;
    communicationCache->setCachedReceptionDecision(radio, transmission, part,
            new ReceptionDecision(reception, part, aboveThreshold, true, success));
    const char *disposition = overlap ? "unsupported-overlap" : success ? "received" :
            power > W(0) ? "below-sensitivity" : "no-optical-power";
    if (power == W(0)) {
        const auto status = check_and_cast<const OpticalPathLoss *>(pathLoss)->computeLinkGain(transmission, signal->getArrival()).status;
        switch (status) {
            case OpticalPathLoss::LinkStatus::INVALID_GEOMETRY: disposition = "invalid-geometry"; break;
            case OpticalPathLoss::LinkStatus::NEAR_FIELD: disposition = "near-field"; break;
            case OpticalPathLoss::LinkStatus::OUTSIDE_BEAM: disposition = "outside-beam"; break;
            case OpticalPathLoss::LinkStatus::OUTSIDE_FIELD_OF_VIEW: disposition = "outside-field-of-view"; break;
            case OpticalPathLoss::LinkStatus::IN_DOMAIN: break;
        }
    }
    emit(opticalReceptionDispositionSignal, disposition, const_cast<cObject *>(check_and_cast<const cObject *>(reception)));
    return success;
}

const IReceptionDecision *OpticalRadioMedium::getReceptionDecision(const IRadio *radio, const IListening *listening,
        const ITransmission *transmission, IRadioSignal::SignalPart part) const
{
    const auto decision = communicationCache->getCachedReceptionDecision(radio, transmission, part);
    if (!decision)
        throw cRuntimeError("Optical reception decision is unavailable before an attempted whole frame completes");
    return decision;
}

const IReceptionResult *OpticalRadioMedium::computeReceptionResult(const IRadio *radio, const IListening *listening,
        const ITransmission *transmission) const
{
    const auto decision = getReceptionDecision(radio, listening, transmission, IRadioSignal::SIGNAL_PART_WHOLE);
    const auto reception = decision->getReception();
    auto packet = transmission->getPacket()->dup();
    packet->clearTags();
    packet->addTag<PacketProtocolTag>()->setProtocol(transmission->getPacket()->getTag<PacketProtocolTag>()->getProtocol());
    packet->addTag<SignalPowerInd>()->setPower(OpticalReceiver::getReceivedPower(reception));
    auto timing = packet->addTag<SignalTimeInd>();
    timing->setStartTime(reception->getStartTime());
    timing->setEndTime(reception->getEndTime());
    if (!decision->isReceptionSuccessful())
        packet->setBitError(true);
    return new ReceptionResult(reception, new std::vector<const IReceptionDecision *> {decision}, packet);
}

} // namespace inet::physicallayer
