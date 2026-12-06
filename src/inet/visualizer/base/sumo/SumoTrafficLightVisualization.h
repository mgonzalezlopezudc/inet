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

enum class SumoSignalAspect { INACTIVE = -1, STOP, CAUTION, GO };

struct INET_API SumoTrafficLightMovement
{
    std::string controller;
    std::string incomingLane;
    std::string outgoingLane;
    int signalIndex;
    bool isPedestrian;
    bool displayHead;
    Coord start;
    Coord end;
    Coord headPosition;
    Coord direction;

    char getState(const std::map<std::string, std::string>& states) const;
};

INET_API SumoSignalAspect getSumoSignalAspect(char state);
INET_API std::vector<SumoTrafficLightMovement> readSumoTrafficLightMovements(const cXMLElement *network,
        const std::function<bool(const char *)>& isRequested, bool compactHeads);

} // namespace visualizer
} // namespace inet

#endif
