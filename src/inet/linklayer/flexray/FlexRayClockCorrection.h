//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYCLOCKCORRECTION_H
#define __INET_FLEXRAYCLOCKCORRECTION_H

#include <array>
#include <map>
#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::flexray {

// All deviations and correction terms are in integral oscillator microticks.
class INET_API FlexRayClockCorrection
{
  public:
    enum Status { VALID = 0, MISSING_TERM = 1, EXCEEDS_BOUNDS = 2 };

    struct Term {
        int value = 0;
        Status status = VALID;
    };

  protected:
    using CycleSamples = std::array<std::optional<int>, 2>;
    std::map<int, std::array<CycleSamples, 2>> measurements;
    int capacity = 0;
    int localId = 0;
    bool localIncluded = false;

    static Term bounded(int value, int limit);

  public:
    void beginCycle(int capacity, int configuredLocalId, int cycleCount, bool includeLocal, std::array<bool, 2> channels);
    bool measure(int id, int channel, int cycle, int deviation);
    Term getOffset(int cycle, int limit) const;
    Term getRate(int previousRate, int damping, int limit) const;

    static int midpoint(std::vector<int> values);
    static int elapsedMicroticks(int macroticks, int macroPerPeriod, int microPerPeriod);
};

} // namespace inet::flexray

#endif
