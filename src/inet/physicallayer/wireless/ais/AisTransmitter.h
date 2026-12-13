// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISTRANSMITTER_H
#define __INET_AISTRANSMITTER_H

#include "inet/physicallayer/wireless/common/base/packetlevel/TransmitterBase.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_ais
 *
 * Builds a radio transmission from a framed AIS packet. Encoded length includes the framing
 * overhead that consumes airtime.
 */
class INET_API AisTransmitter : public TransmitterBase
{
  public:
    virtual const ITransmission *createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const override;
};

} // namespace inet::physicallayer

#endif
