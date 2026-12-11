// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/janusper/JanusPerReceiver.h"

#include "inet/common/ProtocolTag_m.h"
#include "inet/linklayer/janus/JanusHeaderSerializer.h"
#include "inet/physicallayer/wireless/janusper/JanusPerProfile.h"

namespace inet::physicallayer {

Define_Module(JanusPerReceiver);

void JanusPerReceiver::initialize(int stage)
{
    AcousticPerReceiver::initialize(stage);
    if (stage == INITSTAGE_LOCAL)
        validateJanusPerProfile(getProfile(), Hz(getParentModule()->par("centerFrequency")), Hz(getParentModule()->par("bandwidth")));
}

bool JanusPerReceiver::computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const
{
    const auto protocol = reception->getTransmission()->getPacket()->findTag<PacketProtocolTag>();
    return protocol && protocol->getProtocol() == &janus::janusProtocol &&
           AcousticPerReceiver::computeIsReceptionPossible(listening, reception, part);
}

} // namespace inet::physicallayer
