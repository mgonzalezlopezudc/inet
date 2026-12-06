//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYWAKEUPDETECTOR_H
#define __INET_FLEXRAYWAKEUPDETECTOR_H

#include "inet/common/INETDefs.h"

namespace inet::flexray {

// Qualifies two low phases and their following idle phases. The owner
// schedules the last idle qualification only while the line stays idle.
class FlexRayWakeupDetector
{
  private:
    simtime_t minimumLow;
    simtime_t minimumIdle;
    simtime_t window;
    simtime_t lowStart;
    simtime_t firstLow;
    simtime_t idleStart;
    bool haveFirst = false;
    bool low = false;

  public:
    void configure(simtime_t minimumLow, simtime_t minimumIdle, simtime_t window)
    {
        this->minimumLow = minimumLow;
        this->minimumIdle = minimumIdle;
        this->window = window;
        reset();
    }

    void reset()
    {
        haveFirst = false;
        low = false;
    }

    simtime_t transition(bool nextLow, simtime_t now)
    {
        if (low == nextLow)
            return SimTime::getMaxTime();
        low = nextLow;
        if (low) {
            if (haveFirst && now - idleStart < minimumIdle)
                haveFirst = false;
            lowStart = now;
        }
        else if (now - lowStart < minimumLow)
            haveFirst = false;
        else {
            idleStart = now;
            auto qualification = now + minimumIdle;
            if (haveFirst && qualification - firstLow <= window) {
                haveFirst = false;
                return qualification;
            }
            firstLow = lowStart;
            haveFirst = true;
        }
        return SimTime::getMaxTime();
    }
};

} // namespace inet::flexray

#endif
