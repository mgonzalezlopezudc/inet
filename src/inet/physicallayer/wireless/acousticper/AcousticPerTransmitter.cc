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

Define_Module(AcousticPerTransmitter);

void AcousticPerTransmitter::initialize(int stage)
{
    GenericTransmitter::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        profile = std::make_unique<AcousticPerProfile>(resolveResourcePath(par("metadataFile")).c_str());
        if (profile->phasedTiming || profile->profileId != par("profileId").stringValue() ||
            profile->payloadBits != b(par("payloadLength")).get() ||
            profile->frameBits != (b(par("payloadLength")) + headerLength).get() || profile->bitrate != bps(par("profileBitrate")).get() ||
            profile->bitrate != bitrate.get() || preambleDuration != SIMTIME_ZERO)
            throw cRuntimeError("Acoustic PER transmitter configuration does not match profile metadata");
    }
}

const ITransmission *AcousticPerTransmitter::createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const
{
    auto header = packet->peekAtFront<GenericPhyHeader>();
    auto payloadLength = packet->getDataLength() - header->getChunkLength();
    if (payloadLength != b(par("payloadLength")))
        throw cRuntimeError("Packet length does not match the configured acoustic PER profile");
    auto request = const_cast<Packet *>(packet)->findTag<SignalBitrateReq>();
    auto effectiveBitrate = request ? request->getDataBitrate() : bitrate;
    if (!(effectiveBitrate > bps(0)) || effectiveBitrate != bps(par("profileBitrate")))
        throw cRuntimeError("Packet bitrate does not match the configured acoustic PER profile");
    auto headerDuration = (headerLength / effectiveBitrate).get<s>();
    auto dataDuration = (payloadLength / effectiveBitrate).get<s>();
    auto mobility = radio->getAntenna()->getMobility();
    auto position = mobility->getCurrentPosition();
    auto orientation = mobility->getCurrentAngularPosition();
    std::unique_ptr<const ITransmissionAnalogModel> analog(getAnalogModel()->createAnalogModel(preambleDuration, headerDuration, dataDuration, Hz(NaN), Hz(NaN), W(NaN)));
    auto band = dynamic_cast<const INarrowbandSignalAnalogModel *>(analog.get());
    if (!band || band->getCenterFrequency().get() != profile->centerFrequencyHz || band->getBandwidth().get() != profile->bandwidthHz)
        throw cRuntimeError("Transmission band does not match acoustic PER profile metadata");
    return new AcousticPerTransmission(par("profileId").stringValue(), payloadLength, radio, packet, startTime,
        startTime + preambleDuration + headerDuration + dataDuration, preambleDuration, headerDuration, dataDuration,
        position, position, orientation, orientation, nullptr, nullptr, nullptr, nullptr, analog.release());
}

} // namespace inet::physicallayer
