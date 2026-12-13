// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_FIXEDACOUSTICMODEMTRANSMISSION_H
#define __INET_FIXEDACOUSTICMODEMTRANSMISSION_H

#include "inet/physicallayer/wireless/common/base/packetlevel/TransmissionBase.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Identifies a headerless modem service unit so the receiver can distinguish it from other acoustic
 * transmissions.
 */
class FixedAcousticModemTransmission : public TransmissionBase
{
  public:
    using TransmissionBase::TransmissionBase;
};

} // namespace inet::physicallayer

#endif
