//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYWAKEUPDETECTOR_H
#define __INET_FLEXRAYWAKEUPDETECTOR_H

#include <optional>

#include "inet/common/INETDefs.h"

namespace inet::flexray {

// Qualifies two low phases and their following idle phases. The owner
// schedules the last idle qualification only while the line stays idle.
class FlexRayWakeupDetector
{
  public:
    enum class Activity { IDLE, LOW, FRAME };

  private:
    simtime_t minimumLow;
    simtime_t minimumIdle;
    simtime_t window;
    simtime_t lowStart;
    simtime_t firstLow;
    simtime_t idleStart;
    bool haveFirst = false;
    Activity activity = Activity::IDLE;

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
        activity = Activity::IDLE;
    }

    // An unchanged input leaves the owner's timer alone. A transition returns
    // the replacement deadline, or maximum time when no qualification is pending.
    std::optional<simtime_t> transition(Activity nextActivity, simtime_t now)
    {
        if (activity == nextActivity)
            return std::nullopt;
        auto previous = activity;
        activity = nextActivity;
        if (activity == Activity::FRAME)
            haveFirst = false;
        else if (activity == Activity::LOW) {
            if (haveFirst && now - idleStart < minimumIdle)
                haveFirst = false;
            lowStart = now;
        }
        else if (previous == Activity::LOW) {
            if (now - lowStart < minimumLow)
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
        }
        return SimTime::getMaxTime();
    }
};

} // namespace inet::flexray

#endif
