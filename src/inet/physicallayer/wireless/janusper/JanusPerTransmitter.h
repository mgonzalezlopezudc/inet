// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSPERTRANSMITTER_H
#define __INET_JANUSPERTRANSMITTER_H

#include "inet/physicallayer/wireless/acousticper/AcousticPerProfile.h"
#include "inet/physicallayer/wireless/janus/JanusTransmitter.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_janus
 *
 * Attaches the packet error profile to a baseline JANUS transmission while preserving its phased
 * timing.
 */
class INET_API JanusPerTransmitter : public JanusTransmitter
{
  private:
    std::unique_ptr<AcousticPerProfile> profile;

  protected:
    virtual void initialize(int stage) override;
    virtual const ITransmission *createBaselineTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime,
        const Coord& position, const Quaternion& orientation, std::unique_ptr<const ITransmissionAnalogModel> analog) const override;
};

} // namespace inet::physicallayer

#endif
