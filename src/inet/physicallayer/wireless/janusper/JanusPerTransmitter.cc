// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/janusper/JanusPerTransmitter.h"

#include "inet/physicallayer/wireless/acousticper/AcousticPerTransmission.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/INarrowbandSignalAnalogModel.h"
#include "inet/physicallayer/wireless/janusper/JanusPerProfile.h"

namespace inet::physicallayer {

Define_Module(JanusPerTransmitter);

void JanusPerTransmitter::initialize(int stage)
{
    JanusTransmitter::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        profile = std::make_unique<AcousticPerProfile>(resolveResourcePath(par("metadataFile")).c_str());
        if (profile->profileId != par("profileId").stringValue())
            throw cRuntimeError("JANUS transmitter profile identity does not match the metadata");
        validateJanusPerProfile(*profile, Hz(getParentModule()->par("centerFrequency")), Hz(par("bandwidth")));
    }
}

const ITransmission *JanusPerTransmitter::createBaselineTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime,
        const Coord& position, const Quaternion& orientation, std::unique_ptr<const ITransmissionAnalogModel> analog) const
{
    const auto band = dynamic_cast<const INarrowbandSignalAnalogModel *>(analog.get());
    if (!band || band->getCenterFrequency().get() != profile->centerFrequencyHz || band->getBandwidth().get() != profile->bandwidthHz)
        throw cRuntimeError("Transmission band does not match the JANUS PER profile");
    return new AcousticPerTransmission(profile->profileId.c_str(), packet->getDataLength(), radio, packet,
        startTime, startTime + preambleDuration + dataDuration, preambleDuration, SIMTIME_ZERO, dataDuration,
        position, position, orientation, orientation, nullptr, nullptr, nullptr, nullptr, analog.release());
}

} // namespace inet::physicallayer
