// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_UNDERWATERMISSIONPHASE_H
#define __INET_UNDERWATERMISSIONPHASE_H

#include <cstdint>

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Identifies the current approach, sampling dwell, departure or parked state of an underwater
 * mission.
 */
enum class UnderwaterMissionPhase : int64_t { APPROACH, DWELL, DEPARTURE, PARKED };

/// An integer signal emitted on the initial phase and every subsequent phase change.
inline constexpr char UNDERWATER_MISSION_PHASE_CHANGED[] = "underwaterMissionPhaseChanged";

} // namespace inet

#endif
