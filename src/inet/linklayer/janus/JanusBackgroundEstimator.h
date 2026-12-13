// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSBACKGROUNDESTIMATOR_H
#define __INET_JANUSBACKGROUNDESTIMATOR_H

#include <cmath>

#include "inet/common/INETDefs.h"
#include "inet/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::janus {

/**
 * @ingroup maritime_janus
 *
 * Estimates linear in-band power from consecutive observation windows. The busy test compares a new
 * measurement with the estimated background.
 */
class JanusBackgroundEstimator
{
  private:
    int samples = 0;
    double estimate = 0;

  public:
    void reset() { samples = 0; estimate = 0; }
    /**
     * Update the running mean with nonnegative linear power. Returns true on the last window of
     * the initialization period.
     */
    bool addInitialSample(double power)
    {
        if (!std::isfinite(power) || power < 0)
            throw cRuntimeError("JANUS observed power must be finite and nonnegative");
        samples++;
        estimate += (power - estimate) / samples;
        return samples == initialObservationChips / observationChips;
    }
    double getEstimate() const { return estimate; }
    /**
     * Report busy only when the observed power exceeds the background estimate by more than 3
     * dB.
     */
    bool isBusy(double power) const
    {
        if (!std::isfinite(power) || power < 0)
            throw cRuntimeError("JANUS observed power must be finite and nonnegative");
        return power > estimate * std::pow(10, 0.3);
    }
    /** Smooth the estimate using a weight of 1/32 for a busy window and 1/4 for an idle one. */
    void update(double power, bool busy)
    {
        estimate += (power - estimate) / (busy ? 32 : 4);
    }
};

} // namespace inet::janus

#endif
