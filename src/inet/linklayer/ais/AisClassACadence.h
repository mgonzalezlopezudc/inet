// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISCLASSACADENCE_H
#define __INET_AISCLASSACADENCE_H

#include <cmath>

#include "inet/common/INETDefs.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Class A base interval before synchronization, assignment and turn adjustments.
 * The MAC qualifies anchor dragging from successive motion samples.
 */
struct AisClassACadence
{
    intval_t navigationStatus;
    double speedKnots;

    bool atAnchor() const { return navigationStatus == 1; }
    bool monitorsAnchor() const { return (atAnchor() || navigationStatus == 5) && (!std::isfinite(speedKnots) || speedKnots <= 3); }
    bool isHighSpeed() const { return speedKnots > 23; }

    simtime_t interval(bool draggingQualified) const
    {
        if (monitorsAnchor())
            return SimTime(atAnchor() && draggingQualified ? 10 : 180);
        return SimTime(isHighSpeed() ? 2 : speedKnots > 14 ? 6 : 10);
    }
};

} // namespace inet::ais

#endif
