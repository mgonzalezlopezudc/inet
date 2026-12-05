//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOOBSERVATIONREADER_H
#define __INET_SUMOOBSERVATIONREADER_H

#include <limits>

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

// Both SUMO client APIs expose the same vehicle and simulation domains.
template<typename Simulation, typename Vehicle>
SumoObservation readSumoObservation(double invalidValue)
{
    auto normalize = [invalidValue](double value) {
        return value == invalidValue ? std::numeric_limits<double>::quiet_NaN() : value;
    };

    Simulation::step(0);
    SumoObservation observation;
    observation.time = Simulation::getTime();
    observation.departed = Simulation::getDepartedIDList();
    observation.arrived = Simulation::getArrivedIDList();
    observation.teleporting = Simulation::getStartingTeleportIDList();
    for (const auto& id : Vehicle::getIDList()) {
        auto position = Vehicle::getPosition(id);
        observation.vehicles.emplace(id, SumoVehicleState{
            Coord(normalize(position.x), normalize(position.y), 0),
            normalize(Vehicle::getAngle(id)),
            normalize(Vehicle::getSpeed(id)),
            normalize(Vehicle::getAcceleration(id))});
    }
    return observation;
}

} // namespace inet

#endif
