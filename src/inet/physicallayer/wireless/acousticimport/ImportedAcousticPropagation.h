// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IMPORTEDACOUSTICPROPAGATION_H
#define __INET_IMPORTEDACOUSTICPROPAGATION_H

#include "inet/physicallayer/wireless/common/base/packetlevel/PropagationBase.h"

namespace inet {
namespace physicallayer {

class AcousticChannelData;

/**
 * @ingroup maritime_acoustic
 *
 * Selects the dataset path at transmission departure and constructs an arrival with its delay and
 * snapshot identity.
 */
class INET_API ImportedAcousticPropagation : public PropagationBase
{
  protected:
    const AcousticChannelData *channelData = nullptr;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;

  public:
    /**
     * Bounds arrival completion and retention so the replay data remain available throughout
     * reception.
     */
    struct TimeBounds {
        simtime_t latestArrivalEnd;
        simtime_t latestRetention;
    };

    /**
     * Include the maximum packet duration and path delay for a departure one tick before the
     * exclusive end.
     */
    static simtime_t computeLatestArrivalEnd(simtime_t exclusiveDepartureEnd, simtime_t maxDuration, simtime_t maxDelay);
    /**
     * Extend the latest arrival by the cache duration. Require the cache to cover a
     * maximum-length packet and reject simulation time overflow.
     */
    static TimeBounds computeTimeBounds(simtime_t exclusiveDepartureEnd, simtime_t maxDuration, simtime_t maxDelay,
            simtime_t cacheDuration);
    virtual const IArrival *computeArrival(const ITransmission *transmission, IMobility *mobility) const override;
};

} // namespace physicallayer
} // namespace inet

#endif
