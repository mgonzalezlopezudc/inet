// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VBFFORWARDERHISTORY_H
#define __INET_VBFFORWARDERHISTORY_H

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>

#include "inet/networklayer/contract/ipv4/Ipv4Address.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Records distinct senders for one pending vector-based forwarding decision.
 * HH-VBF only checks the initial sender. Fixed-pipe VBF also scores later
 * copies inside the pipe and decides whether to relay at the original deadline.
 */
class INET_API VbfForwarderHistory
{
  private:
    std::set<Ipv4Address> forwarders;
    long double minimumSuitability = std::numeric_limits<long double>::infinity();
    bool overflowed = false;

  public:
    bool contains(Ipv4Address peer) const { return forwarders.count(peer) != 0; }

    // Both vectors originate at the sender of the duplicate.
    bool shouldCancelHhVbf(Ipv4Address peer, const std::array<int64_t, 3>& hopMm, const std::array<int64_t, 3>& towardTargetMm,
            int64_t rangeMm, int64_t redundancyRadiusMm) const;

    void observe(Ipv4Address peer, long double suitability, size_t capacity)
    {
        if (contains(peer))
            return;
        if (forwarders.size() >= capacity) {
            overflowed = true;
            return;
        }
        forwarders.insert(peer);
        minimumSuitability = std::min(minimumSuitability, suitability);
    }

    bool shouldForward(long double threshold) const
    {
        if (overflowed || forwarders.empty())
            return false;
        // An exact zero stays below any positive threshold even if scaling underflows.
        if (minimumSuitability == 0)
            return threshold > 0;
        const auto additional = std::min(forwarders.size() - 1, static_cast<size_t>(std::numeric_limits<int>::max()));
        return minimumSuitability < std::ldexp(threshold, -static_cast<int>(additional));
    }
};

} // namespace inet

#endif
