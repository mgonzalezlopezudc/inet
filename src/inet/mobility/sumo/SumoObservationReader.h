//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOOBSERVATIONREADER_H
#define __INET_SUMOOBSERVATIONREADER_H

#include <cmath>
#include <limits>

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

/**
 * Advances a SUMO client (`libsumo` or `libtraci`) by one step and reads vehicle observations.
 *
 * Both SUMO client APIs expose the same `Simulation` and `Vehicle` domains.
 * Sentinel invalid values returned by SUMO are normalized to quiet NaN.
 *
 * @tparam Simulation SUMO client Simulation domain type (`libsumo::Simulation` or `libtraci::Simulation`).
 * @tparam Vehicle SUMO client Vehicle domain type (`libsumo::Vehicle` or `libtraci::Vehicle`).
 * @param invalidValue Sentinel numeric value used by the SUMO client to denote missing readings.
 * @param observeVehicleLanes When true, reads lane, road edge, lane position, and next traffic light per vehicle.
 */
template<typename Simulation, typename Vehicle>
SumoObservation readSumoObservation(double invalidValue, bool observeVehicleLanes)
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
        SumoVehicleState state{
            Coord(normalize(position.x), normalize(position.y), 0),
            normalize(Vehicle::getAngle(id)),
            normalize(Vehicle::getSpeed(id)),
            normalize(Vehicle::getAcceleration(id))};
        if (observeVehicleLanes) {
            auto laneId = Vehicle::getLaneID(id);
            if (!laneId.empty()) {
                auto edgeId = Vehicle::getRoadID(id);
                auto positionOnLane = normalize(Vehicle::getLanePosition(id));
                SumoVehicleApproach approach{std::move(edgeId), std::move(laneId), std::nullopt, std::nullopt};
                if (std::isfinite(positionOnLane) && positionOnLane >= 0)
                    approach.lanePosition = positionOnLane;
                auto signals = Vehicle::getNextTLS(id);
                if (!signals.empty()) {
                    const auto& signal = signals.front();
                    if (!signal.id.empty() && signal.tlIndex >= 0 && std::isfinite(signal.dist) && signal.dist >= 0)
                        approach.signal = SumoUpcomingSignal{signal.id, signal.tlIndex, signal.dist, signal.state};
                }
                state.approach = std::move(approach);
            }
        }
        observation.vehicles.emplace(id, std::move(state));
    }
    return observation;
}

/**
 * Reads active walking and waiting pedestrians from a SUMO client (`libsumo` or `libtraci`).
 *
 * @tparam Simulation SUMO client Simulation domain type.
 * @tparam Person SUMO client Person domain type.
 * @param invalidPosition Sentinel coordinate value denoting an invalid or unavailable position.
 * @param walkingStage SUMO stage type constant representing a walking stage.
 * @param waitingStage SUMO stage type constant representing a waiting stage.
 */
template<typename Simulation, typename Person>
SumoPedestrianObservation readSumoPedestrianObservation(double invalidPosition, int walkingStage, int waitingStage)
{
    SumoPedestrianObservation observation;
    observation.departed = Simulation::getDepartedPersonIDList();
    observation.arrived = Simulation::getArrivedPersonIDList();
    for (const auto& id : Person::getIDList()) {
        int stage = Person::getStage(id).type;
        if (stage != walkingStage && stage != waitingStage)
            continue;
        auto position = Person::getPosition(id);
        if (position.x == invalidPosition || position.y == invalidPosition)
            continue;
        observation.samples.emplace(id, SumoPedestrianState{
            Coord(position.x, position.y, 0), Person::getAngle(id), Person::getSpeed(id), Person::getRoadID(id)});
    }
    return observation;
}

} // namespace inet

#endif
