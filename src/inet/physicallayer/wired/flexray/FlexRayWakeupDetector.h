//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYWAKEUPDETECTOR_H
#define __INET_FLEXRAYWAKEUPDETECTOR_H

#include <optional>

#include "inet/common/INETDefs.h"

namespace inet::flexray {

/**
 * Stateful detector qualifying FlexRay two-symbol wakeup patterns.
 *
 * Qualifies two low phases and their following idle phases within a configured
 * detection window. The owner schedules the last idle qualification timer only
 * while the line remains idle.
 */
class FlexRayWakeupDetector
{
  public:
    /**
     * Physical wire activity state observed by the wakeup detector.
     */
    enum class Activity {
        /// Bus is idle (recessive).
        IDLE,
        /// Bus is driven low without frame framing (potential wakeup pulse).
        LOW,
        /// A framed FlexRay signal is active on the bus.
        FRAME
    };

  private:
    /// Minimum required low-phase duration (`gdWakeupRxLow`).
    simtime_t minimumLow;
    /// Minimum required idle-phase duration following each low phase (`gdWakeupRxIdle`).
    simtime_t minimumIdle;
    /// Maximum window spanning from the first low start to second idle qualification (`gdWakeupRxWindow`).
    simtime_t window;
    /// Start time of the current or most recent low phase.
    simtime_t lowStart;
    /// Start time of the first qualified low phase.
    simtime_t firstLow;
    /// Start time of the idle phase following the first qualified low phase.
    simtime_t idleStart;
    /// True once a first low phase meeting @ref minimumLow has been observed.
    bool haveFirst = false;
    /// Current tracked wire @ref Activity state.
    Activity activity = Activity::IDLE;

  public:
    /**
     * Configures wakeup qualification timing bounds and resets detector state.
     * @param minimumLow Minimum required duration of each low phase.
     * @param minimumIdle Minimum required duration of each following idle phase.
     * @param window Maximum allowed interval enclosing both wakeup symbols.
     */
    void configure(simtime_t minimumLow, simtime_t minimumIdle, simtime_t window)
    {
        this->minimumLow = minimumLow;
        this->minimumIdle = minimumIdle;
        this->window = window;
        reset();
    }

    /// Resets the detector to the initial idle state with no pending wakeup symbol.
    void reset()
    {
        haveFirst = false;
        activity = Activity::IDLE;
    }

    /**
     * Advances the wakeup detector state machine on a wire activity sample.
     *
     * An unchanged input leaves the owner's timer alone (`std::nullopt`). A state
     * transition returns the replacement qualification deadline, or
     * `SimTime::getMaxTime()` when no qualification is pending.
     *
     * @param nextActivity Newly observed wire @ref Activity state.
     * @param now Current simulation time.
     * @return Optional replacement timer deadline, or `std::nullopt` if @p nextActivity is unchanged.
     */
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
