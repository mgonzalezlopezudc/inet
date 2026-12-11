// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>

#include "inet/common/ModuleAccess.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerMedium.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerRadio.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerReceiver.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerTransmission.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerTransmitter.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INarrowbandSignalAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionResult.h"
#include "inet/physicallayer/wireless/generic/GenericPhyHeader_m.h"

namespace inet::physicallayer {

Define_Module(AcousticPerMedium);

bool AcousticPerMedium::isAuthorized(const IRadio *radio, const ITransmission *transmission) const
{
    return authorizedRadio == radio && authorizedTransmission == transmission;
}

void AcousticPerMedium::addRadio(const IRadio *radio)
{
    if (!dynamic_cast<const AcousticPerRadio *>(radio))
        throw cRuntimeError("AcousticPerMedium requires paired AcousticPerRadio modules");
    RadioMedium::addRadio(radio);
    registeredRadios.insert(radio);
}

void AcousticPerMedium::removeRadio(const IRadio *radio)
{
    if (registeredRadios.erase(radio))
        RadioMedium::removeRadio(radio);
}

const IReceptionDecision *AcousticPerMedium::getReceptionDecision(const IRadio *radio, const IListening *listening, const ITransmission *transmission, IRadioSignal::SignalPart part) const
{
    if (part != IRadioSignal::SIGNAL_PART_WHOLE)
        throw cRuntimeError("Acoustic PER supports whole-signal reception only");
    if (!communicationCache->getCachedReceptionDecision(radio, transmission, part))
        throw cRuntimeError("Acoustic PER outcome is unavailable before the eligible reception ends");
    return RadioMedium::getReceptionDecision(radio, listening, transmission, part);
}

const IReceptionResult *AcousticPerMedium::getReceptionResult(const IRadio *radio, const IListening *listening, const ITransmission *transmission) const
{
    if (!communicationCache->getCachedReceptionDecision(radio, transmission, IRadioSignal::SIGNAL_PART_WHOLE))
        throw cRuntimeError("Acoustic PER result is unavailable before the eligible reception ends");
    return RadioMedium::getReceptionResult(radio, listening, transmission);
}

const IReceptionDecision *AcousticPerMedium::computeReceptionDecision(const IRadio *radio, const IListening *listening, const ITransmission *transmission, IRadioSignal::SignalPart part) const
{
    if (!isAuthorized(radio, transmission) || part != IRadioSignal::SIGNAL_PART_WHOLE)
        throw cRuntimeError("Unauthorized acoustic PER outcome computation");
    receptionDecisionComputationCount++;
    auto reception = getReception(radio, transmission);
    auto interference = getInterference(radio, listening, transmission);
    auto snir = getSNIR(radio, transmission);
    return check_and_cast<const AcousticPerReceiver *>(radio->getReceiver())->commitDecision(listening, reception, part, interference, snir);
}

} // namespace inet::physicallayer
