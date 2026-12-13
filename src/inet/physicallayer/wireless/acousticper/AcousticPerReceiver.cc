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

/**
 * @ingroup maritime_acoustic
 *
 * Keeps the outcome of a whole-signal packet error trial with the reception decision.
 */
class AcousticPerDecision : public ReceptionDecision
{
  public:
    const double prediction;
    const double linearSnir;
    AcousticPerDecision(const IReception *reception, IRadioSignal::SignalPart part, bool possible, bool attempted, bool successful, double prediction, double linearSnir) :
        ReceptionDecision(reception, part, possible, attempted, successful), prediction(prediction), linearSnir(linearSnir) {}
};

Define_Module(AcousticPerReceiver);

void AcousticPerReceiver::initialize(int stage)
{
    GenericReceiver::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        profile = std::make_unique<AcousticPerProfile>(resolveResourcePath(par("metadataFile")).c_str());
        if (profile->profileId != par("profileId").stringValue() || profile->payloadBits != b(par("payloadLength")).get() ||
            (!profile->phasedTiming && profile->bitrate != bps(par("profileBitrate")).get()) ||
            profile->statistic != par("snirStatistic").stringValue())
            throw cRuntimeError("Acoustic PER receiver configuration does not match profile metadata");
        table = std::make_unique<AcousticPerTable>(resolveResourcePath(par("tableFile")).c_str());
    }
}

void AcousticPerReceiver::finish()
{
    recordScalar("PER attempts", attemptCount);
    recordScalar("PER failures", failureCount);
    recordScalar("PER outside table range", outOfRangeCount);
}

bool AcousticPerReceiver::computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const
{
    auto transmission = dynamic_cast<const AcousticPerTransmission *>(reception->getTransmission());
    auto band = transmission ? dynamic_cast<const INarrowbandSignalAnalogModel *>(transmission->getAnalogModel()) : nullptr;
    if (!transmission || transmission->getProfileId() != par("profileId").stringValue() ||
        transmission->getPayloadLength() != b(par("payloadLength")) ||
        transmission->getPacket()->getDataLength() != b(profile->frameBits) ||
        !band || band->getCenterFrequency().get() != profile->centerFrequencyHz || band->getBandwidth().get() != profile->bandwidthHz ||
        transmission->getPreambleDuration() != profile->preambleDuration ||
        transmission->getHeaderDuration() != profile->headerDuration ||
        transmission->getDataDuration() != profile->dataDuration ||
        transmission->getDuration() != profile->preambleDuration + profile->headerDuration + profile->dataDuration)
        return false;
    return GenericReceiver::computeIsReceptionPossible(listening, reception, part);
}

bool AcousticPerReceiver::computeIsReceptionSuccessful(const IListening *, const IReception *, IRadioSignal::SignalPart, const IInterference *, const ISnir *) const
{
    throw cRuntimeError("Acoustic PER outcome must be queried from its paired medium");
}

const IReceptionDecision *AcousticPerReceiver::computeReceptionDecision(const IListening *, const IReception *, IRadioSignal::SignalPart, const IInterference *, const ISnir *) const
{
    throw cRuntimeError("Acoustic PER outcome must be queried from its paired medium");
}

const IReceptionDecision *AcousticPerReceiver::commitDecision(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part, const IInterference *interference, const ISnir *snir) const
{
    auto radio = reception->getReceiverRadio();
    auto perMedium = dynamic_cast<const AcousticPerMedium *>(radio->getMedium());
    if (!perMedium || !perMedium->isAuthorized(radio, reception->getTransmission()) || part != IRadioSignal::SIGNAL_PART_WHOLE)
        throw cRuntimeError("Unauthorized acoustic PER outcome computation");
    bool possible = computeIsReceptionPossible(listening, reception, part);
    bool attempted = possible && computeIsReceptionAttempted(listening, reception, part, interference);
    double prediction = NaN;
    double linearSnir = NaN;
    bool success = false;
    if (attempted) {
        linearSnir = !strcmp(par("snirStatistic"), "min") ? snir->getMin() : snir->getMean();
        auto value = table->lookup(linearSnir);
        prediction = value.first;
        outOfRangeCount += value.second;
        attemptCount++;
        success = prediction == 0 || (prediction != 1 && getRNG(0)->doubleRand() >= prediction);
        failureCount += !success;
    }
    return new AcousticPerDecision(reception, part, possible, attempted, success, prediction, linearSnir);
}

const IReceptionResult *AcousticPerReceiver::computeReceptionResult(const IListening *listening, const IReception *reception, const IInterference *interference, const ISnir *snir, const std::vector<const IReceptionDecision *> *decisions) const
{
    auto decision = check_and_cast<const AcousticPerDecision *>(decisions->at(0));
    auto base = GenericReceiver::computeReceptionResult(listening, reception, interference, snir, decisions);
    auto packet = base->getPacket()->dup();
    auto copiedDecisions = new std::vector<const IReceptionDecision *>(*decisions);
    delete base;
    auto tag = packet->addTagIfAbsent<ErrorRateInd>();
    tag->setPacketErrorRate(decision->prediction);
    tag->setBitErrorRate(NaN);
    tag->setSymbolErrorRate(NaN);
    return new ReceptionResult(reception, copiedDecisions, packet);
}

} // namespace inet::physicallayer
