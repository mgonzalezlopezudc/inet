// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MOBILEACOUSTICMOBILITY_H
#define __INET_MOBILEACOUSTICMOBILITY_H

#include "inet/mobility/single/BonnMotionMobility.h"
#include "inet/physicallayer/wireless/acousticimport/AcousticChannelData.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Replays the validated track from a version 2 acoustic dataset so endpoint motion and channel
 * snapshots share a timeline.
 */
class INET_API MobileAcousticMobility : public BonnMotionMobility
{
  private:
    AcousticChannelData *channelData = nullptr;
    const AcousticChannelData::Track *track = nullptr;
    std::string endpointId;

  protected:
    virtual void initialize(int stage) override;
    virtual void move() override;

  public:
    bool isBoundTo(const AcousticChannelData *owner, const std::string& id) const
    {
        return channelData == owner && endpointId == id;
    }
};

} // namespace inet::physicallayer

#endif
