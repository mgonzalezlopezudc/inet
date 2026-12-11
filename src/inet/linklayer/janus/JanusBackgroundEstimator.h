// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSBACKGROUNDESTIMATOR_H
#define __INET_JANUSBACKGROUNDESTIMATOR_H

#include <cmath>

#include "inet/common/INETDefs.h"
#include "inet/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::janus {

// Estimates linear in-band power from consecutive observation windows.
class JanusBackgroundEstimator
{
  private:
    int samples = 0;
    double estimate = 0;

  public:
    void reset() { samples = 0; estimate = 0; }
    bool addInitialSample(double power)
    {
        if (!std::isfinite(power) || power < 0)
            throw cRuntimeError("JANUS observed power must be finite and nonnegative");
        samples++;
        estimate += (power - estimate) / samples;
        return samples == initialObservationChips / observationChips;
    }
    double getEstimate() const { return estimate; }
    bool isBusy(double power) const
    {
        if (!std::isfinite(power) || power < 0)
            throw cRuntimeError("JANUS observed power must be finite and nonnegative");
        return power > estimate * std::pow(10, 0.3);
    }
    void update(double power, bool busy)
    {
        estimate += (power - estimate) / (busy ? 32 : 4);
    }
};

} // namespace inet::janus

#endif
