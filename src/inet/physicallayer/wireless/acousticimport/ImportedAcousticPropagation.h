// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IMPORTEDACOUSTICPROPAGATION_H
#define __INET_IMPORTEDACOUSTICPROPAGATION_H

#include "inet/physicallayer/wireless/common/base/packetlevel/PropagationBase.h"

namespace inet {
namespace physicallayer {

class AcousticChannelData;

class INET_API ImportedAcousticPropagation : public PropagationBase
{
  protected:
    const AcousticChannelData *channelData = nullptr;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;

  public:
    struct TimeBounds {
        simtime_t latestArrivalEnd;
        simtime_t latestRetention;
    };

    static simtime_t computeLatestArrivalEnd(simtime_t exclusiveDepartureEnd, simtime_t maxDuration, simtime_t maxDelay);
    static TimeBounds computeTimeBounds(simtime_t exclusiveDepartureEnd, simtime_t maxDuration, simtime_t maxDelay,
            simtime_t cacheDuration);
    virtual const IArrival *computeArrival(const ITransmission *transmission, IMobility *mobility) const override;
};

} // namespace physicallayer
} // namespace inet

#endif
