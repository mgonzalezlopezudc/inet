// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>

#include "inet/common/ProtocolTag_m.h"
#include "inet/linklayer/acousticfama/AcousticFamaFrameCodec.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ISnir.h"
#include "inet/physicallayer/wireless/common/signal/WirelessSignal.h"
#include "inet/physicallayer/wireless/generic/GenericRadio.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Allows the receiver to recover a protected DATA identity separately from validation of the whole
 * frame.
 */
class AcousticFamaIdentityRadio : public GenericRadio
{
  private:
    simtime_t identityDuration;
    double threshold = 0;
    bool identityIntervalReceived = false;

  protected:
    void initialize(int stage) override
    {
        GenericRadio::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            const auto bitrate = getSubmodule("transmitter")->par("bitrate").doubleValue();
            const auto receiver = getSubmodule("receiver");
            threshold = std::pow(10.0, receiver->par("snirThreshold").doubleValue() / 10.0);
            if (par("separateReceptionParts").boolValue() || !std::isfinite(bitrate) || bitrate <= 0 || !std::isfinite(threshold) ||
                receiver->par("snirThresholdMode").stdstringValue() != "min")
                throw cRuntimeError("Protected acoustic FAMA needs a fixed bitrate and minimum SNIR threshold");
            identityDuration = SimTime(26 * 8 / bitrate);
        }
    }

    void endReception(cMessage *timer) override
    {
        if (isReceiverMode(radioMode) &&
            std::find(attemptedReceptionTimers.begin(), attemptedReceptionTimers.end(), timer) != attemptedReceptionTimers.end()) {
            const auto signal = check_and_cast<const WirelessSignal *>(timer->getControlInfo());
            const auto reception = signal->getReception();
            const auto start = reception->getStartTime();
            const auto identityEnd = reception->getStartTime(IRadioSignal::SIGNAL_PART_DATA) + identityDuration;
            if (identityEnd <= reception->getEndTime() && reception->getEndTime() == simTime()) {
                const auto snir = medium->getSNIR(this, signal->getTransmission());
                identityIntervalReceived = snir->getMin(start, identityEnd) > threshold;
            }
        }
        GenericRadio::endReception(timer);
        identityIntervalReceived = false;
    }

    void sendUp(Packet *packet) override
    {
        const auto protocol = packet->findTag<PacketProtocolTag>();
        if (identityIntervalReceived && protocol && protocol->getProtocol() == &acousticFamaProtocol) {
            const auto header = readAcousticFamaIdentity(*packet);
            if (header) {
                const auto indication = packet->addTagIfAbsent<AcousticFamaIdentityInd>();
                indication->setSourceAddress(header->getSourceAddress());
                indication->setDestinationAddress(header->getDestinationAddress());
                indication->setExchangeSequence(header->getExchangeSequence());
            }
        }
        GenericRadio::sendUp(packet);
    }
};

Define_Module(AcousticFamaIdentityRadio);

} // namespace inet::physicallayer
