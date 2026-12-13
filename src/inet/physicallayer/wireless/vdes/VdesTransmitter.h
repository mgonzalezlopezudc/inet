// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESTRANSMITTER_H
#define __INET_VDESTRANSMITTER_H

#include "inet/physicallayer/wireless/common/base/packetlevel/TransmitterBase.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_vdes
 *
 * Uses the selected PHY mode to turn a VDES information block into a timed radio transmission.
 */
class INET_API VdesTransmitter : public TransmitterBase
{
  public:
    virtual const ITransmission *createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const override;
};

} // namespace inet::physicallayer

#endif
