// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/packet/Packet.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/acousticmodemtiming/FixedAcousticModemTransmission.h"
#include "inet/physicallayer/wireless/common/base/packetlevel/TransmitterBase.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IAntenna.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Assigns modem timing to a headerless service unit for comparison of packet airtime across
 * profiles.
 */
class FixedAcousticModemTransmitter : public TransmitterBase
{
  public:
    const ITransmission *createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const override;
};

Define_Module(FixedAcousticModemTransmitter);

const ITransmission *FixedAcousticModemTransmitter::createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const
{
    if (packet->getDataLength() != b(256) || packet->findTag<SignalBitrateReq>())
        throw cRuntimeError("Fixed acoustic modem timing requires a 256-bit service unit without a bitrate override");

    // The documented interval belongs to the whole service unit. In the
    // packet-level model, the uninterrupted interval is the data part.
    const auto duration = SimTime(3900, SIMTIME_MS);
    auto mobility = radio->getAntenna()->getMobility();
    const auto position = mobility->getCurrentPosition();
    const auto orientation = mobility->getCurrentAngularPosition();
    auto analogModel = getAnalogModel()->createAnalogModel(SIMTIME_ZERO, SIMTIME_ZERO, duration, Hz(NaN), Hz(NaN), W(NaN));
    return new FixedAcousticModemTransmission(radio, packet, startTime, startTime + duration, SIMTIME_ZERO, SIMTIME_ZERO, duration,
        position, position, orientation, orientation, nullptr, nullptr, nullptr, nullptr, analogModel);
}

} // namespace inet::physicallayer
