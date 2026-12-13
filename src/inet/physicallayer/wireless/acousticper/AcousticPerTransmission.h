// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERTRANSMISSION_H
#define __INET_ACOUSTICPERTRANSMISSION_H

#include <string>
#include <utility>
#include "inet/physicallayer/wireless/generic/GenericTransmission.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Carries the profile ID and payload length with the signal so receivers can check table
 * applicability.
 */
class INET_API AcousticPerTransmission : public GenericTransmission
{
  private:
    const std::string profileId;
    const b payloadLength;

  public:
    template<typename... Args>
    AcousticPerTransmission(const char *profile, b length, Args&&... args) :
        GenericTransmission(std::forward<Args>(args)...), profileId(profile), payloadLength(length) {}
    const std::string& getProfileId() const { return profileId; }
    b getPayloadLength() const { return payloadLength; }
};

} // namespace inet::physicallayer

#endif
