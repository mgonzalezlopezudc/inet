// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticimport/ImportedAcousticPropagation.h"

#include <cmath>
#include <cstring>

#include "inet/common/ModuleAccess.h"
#include "inet/common/math/Point.h"
#include "inet/physicallayer/wireless/acousticimport/AcousticChannelData.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalTransmitterAnalogModel.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ICommunicationCache.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IMediumLimitCache.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/signal/Arrival.h"

namespace inet {
namespace physicallayer {

Define_Module(ImportedAcousticPropagation);

simtime_t ImportedAcousticPropagation::computeLatestArrivalEnd(simtime_t exclusiveDepartureEnd,
        simtime_t maxDuration, simtime_t maxDelay)
{
    return computeTimeBounds(exclusiveDepartureEnd, maxDuration, maxDelay, maxDuration).latestArrivalEnd;
}

ImportedAcousticPropagation::TimeBounds ImportedAcousticPropagation::computeTimeBounds(simtime_t exclusiveDepartureEnd,
        simtime_t maxDuration, simtime_t maxDelay, simtime_t cacheDuration)
{
    if (exclusiveDepartureEnd <= SIMTIME_ZERO || maxDuration <= SIMTIME_ZERO || maxDelay < SIMTIME_ZERO)
        throw cRuntimeError("Invalid departure, duration, or delay limit");
    if (cacheDuration < maxDuration)
        throw cRuntimeError("Medium cache duration is below the dataset packet duration");
    auto latestDeparture = exclusiveDepartureEnd - SimTime::fromRaw(1);
    auto maximum = SimTime::getMaxTime();
    if (maxDuration > maximum - latestDeparture || maxDelay > maximum - latestDeparture - maxDuration)
        throw cRuntimeError("Latest arrival exceeds the simulation time limit");
    auto latestArrivalEnd = latestDeparture + maxDuration + maxDelay;
    if (cacheDuration > maximum - latestArrivalEnd)
        throw cRuntimeError("Latest cache retention time exceeds the simulation time limit");
    return {latestArrivalEnd, latestArrivalEnd + cacheDuration};
}

void ImportedAcousticPropagation::initialize(int stage)
{
    PropagationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        channelData = getModuleFromPar<AcousticChannelData>(par("channelDataModule"), this);
        if (!std::isfinite(propagationSpeed.get()) || propagationSpeed <= mps(0))
            throw cRuntimeError("Nominal acoustic propagation speed must be finite and positive");
    }
    else if (stage == INITSTAGE_LAST) {
        const auto& dataset = channelData->getDataset();
        auto medium = check_and_cast<const IRadioMedium *>(getParentModule());
        const auto cacheDuration = medium->getMediumLimitCache()->getMaxTransmissionDuration();
        const auto maxDuration = dataset.mobileTracks.empty() ? cacheDuration : dataset.maxPacketDuration;
        try {
            const auto bounds = computeTimeBounds(dataset.end, maxDuration, dataset.maxDelay, cacheDuration);
            if (bounds.latestArrivalEnd >= getUpperBound<simtime_t>())
                throw cRuntimeError("Latest arrival must end below the rectangular dimensional time limit");
        }
        catch (const cRuntimeError& error) {
            throw cRuntimeError("Dataset '%s': %s", dataset.id.c_str(), error.what());
        }
        const char *flatGain = "left s 0dB either e 0dB right";
        medium->getCommunicationCache()->mapRadios([&](const IRadio *radio) {
            if (!radio->getTransmitter())
                return;
            auto transmitter = check_and_cast<const cModule *>(radio->getTransmitter());
            auto analog = check_and_cast<const DimensionalTransmitterAnalogModel *>(transmitter->getSubmodule("analogModel"));
            if (strcmp(analog->par("timeGains").stringValue(), flatGain) != 0 ||
                strcmp(analog->par("frequencyGains").stringValue(), flatGain) != 0 ||
                analog->par("gainFunctionCacheLimit").intValue() != 0 ||
                strcmp(analog->par("frequencyGainsNormalization").stringValue(), "integral") != 0)
                throw cRuntimeError("Dataset '%s': transmitter %s must use the rectangular dimensional profile",
                    dataset.id.c_str(), transmitter->getFullPath().c_str());
        });
    }
}

const IArrival *ImportedAcousticPropagation::computeArrival(const ITransmission *transmission, IMobility *mobility) const
{
    const auto& dataset = channelData->getDataset();
    if (!dataset.mobileTracks.empty() && transmission->getDuration() > dataset.maxPacketDuration)
        throw cRuntimeError("Dataset '%s': transmission exceeds the declared packet duration", dataset.id.c_str());
    const auto& sample = channelData->lookup(transmission, mobility);
    const auto& position = mobility->getCurrentPosition();
    channelData->validateDepartureGeometry(transmission, mobility, position);
    const auto& orientation = mobility->getCurrentAngularPosition();
    arrivalComputationCount++;
    return new Arrival(sample.delay, sample.delay, transmission->getStartTime() + sample.delay,
        transmission->getEndTime() + sample.delay, transmission->getPreambleDuration(),
        transmission->getHeaderDuration(), transmission->getDataDuration(), position, position, orientation, orientation);
}

} // namespace physicallayer
} // namespace inet
