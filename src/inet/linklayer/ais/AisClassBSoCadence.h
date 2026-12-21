// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISCLASSBSOCADENCE_H
#define __INET_AISCLASSBSOCADENCE_H

#include "inet/common/INETDefs.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * The MAC tracks the nominal interval separately to distinguish a temporary
 * turn from a change in the underlying speed or congestion rate.
 */
struct AisClassBSoCadence
{
    simtime_t nominal;
    simtime_t effective;

    static AisClassBSoCadence select(double speedKnots, bool congested, bool changingCourse)
    {
        const auto fast = SimTime(congested ? 15 : 5);
        if (speedKnots > 23)
            return {fast, fast};
        if (speedKnots > 14) {
            const auto nominal = SimTime(congested ? 30 : 15);
            return {nominal, changingCourse ? fast : nominal};
        }
        const auto slow = SimTime(speedKnots > 2 ? 30 : 180);
        return {slow, slow};
    }
};

} // namespace inet::ais

#endif
