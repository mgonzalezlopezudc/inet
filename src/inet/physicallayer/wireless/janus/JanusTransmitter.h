// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSTRANSMITTER_H
#define __INET_JANUSTRANSMITTER_H

#include <memory>

#include "inet/physicallayer/wireless/common/base/packetlevel/TransmitterBase.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_janus
 *
 * Derives baseline packet timing from the acoustic bandwidth and chip counts for the preamble and
 * encoded data.
 */
class INET_API JanusTransmitter : public TransmitterBase
{
  protected:
    simtime_t preambleDuration;
    simtime_t dataDuration;

    virtual void initialize(int stage) override;
    /// Constructs a validated baseline transmission, optionally with simulation metadata.
    virtual const ITransmission *createBaselineTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime,
        const Coord& position, const Quaternion& orientation, std::unique_ptr<const ITransmissionAnalogModel> analog) const;

  public:
    virtual const ITransmission *createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const override;
};

} // namespace inet::physicallayer

#endif
