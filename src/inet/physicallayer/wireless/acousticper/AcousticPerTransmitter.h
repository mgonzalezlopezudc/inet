// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERTRANSMITTER_H
#define __INET_ACOUSTICPERTRANSMITTER_H

#include <memory>
#include "inet/physicallayer/wireless/acousticper/AcousticPerProfile.h"
#include "inet/physicallayer/wireless/generic/GenericTransmitter.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Constructs a transmission tagged with the configured acoustic packet error profile.
 */
class INET_API AcousticPerTransmitter : public GenericTransmitter
{
  private:
    std::unique_ptr<AcousticPerProfile> profile;

  protected:
    virtual void initialize(int stage) override;

  public:
    virtual const ITransmission *createTransmission(const IRadio *radio, const Packet *packet, simtime_t startTime) const override;
};

} // namespace inet::physicallayer

#endif
