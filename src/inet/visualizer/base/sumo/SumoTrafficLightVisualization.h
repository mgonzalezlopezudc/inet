//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRAFFICLIGHTVISUALIZATION_H
#define __INET_SUMOTRAFFICLIGHTVISUALIZATION_H

#include <functional>
#include <map>
#include <vector>

#include "inet/common/geometry/common/Coord.h"

namespace inet {
namespace visualizer {

/**
 * High-level signal aspect derived from a SUMO traffic light state character.
 */
enum class SumoSignalAspect {
    INACTIVE = -1, ///< Signal is off, unknown, or not yet reported.
    STOP, ///< Red / stop aspect (`'r'`, `'R'`).
    CAUTION, ///< Yellow / amber caution aspect (`'y'`, `'Y'`).
    GO ///< Green / go aspect (`'g'`, `'G'`).
};

/**
 * Geometry and controller link metadata for a single signalized SUMO movement.
 */
struct INET_API SumoTrafficLightMovement
{
    std::string controller; ///< SUMO traffic light controller identifier.
    std::string incomingLane; ///< Incoming SUMO lane identifier (`"<edge>_<laneIndex>"`).
    std::string outgoingLane; ///< Outgoing SUMO lane or crossing identifier (`"<edge>_<laneIndex>"`).
    int signalIndex; ///< Zero-based link index into the controller's state string.
    bool isPedestrian; ///< True if the outgoing lane is a pedestrian crossing.
    bool displayHead; ///< True when this movement is rendered as a signal head rather than an arrow.
    Coord start; ///< Movement arrow start coordinate at the incoming lane stop line.
    Coord end; ///< Movement arrow end coordinate at the outgoing lane entry.
    Coord headPosition; ///< World coordinate where a signal head housing is placed.
    Coord direction; ///< Approach orientation vector used to align 3D signal heads.

    /**
     * Looks up this movement's current SUMO signal state character from a controller state map.
     *
     * @param states Map of traffic light state strings keyed by controller ID.
     * @return SUMO state character for `signalIndex`, or `'\0'` if `controller` is absent.
     */
    char getState(const std::map<std::string, std::string>& states) const;
};

/**
 * Maps a single SUMO signal state character to its high-level SumoSignalAspect.
 *
 * @param state SUMO traffic light character (`'r'`, `'R'`, `'y'`, `'Y'`, `'g'`, `'G'`, etc.).
 */
INET_API SumoSignalAspect getSumoSignalAspect(char state);

/**
 * Extracts signalized traffic light movements and signal head placements from a SUMO `<net>` XML element.
 *
 * @param network Root `<net>` XML element of a SUMO road network document.
 * @param isRequested Predicate returning true for traffic light controller IDs to include.
 * @param compactHeads When true, merges single-signal approaches into shared signal heads (`displayHead = true`).
 */
INET_API std::vector<SumoTrafficLightMovement> readSumoTrafficLightMovements(const cXMLElement *network,
        const std::function<bool(const char *)>& isRequested, bool compactHeads);

} // namespace visualizer
} // namespace inet

#endif
