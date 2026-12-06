//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/mobility/sumo/embedded/SumoEmbeddedSession.h"

#include <libsumo/libsumo.h>

#include "inet/mobility/sumo/SumoObservationReader.h"

namespace inet {

Register_Class(SumoEmbeddedSession);

SumoEmbeddedSession::~SumoEmbeddedSession()
{
    close();
}

SumoSession::Clock SumoEmbeddedSession::open(const Options& options)
{
    claimSession();
    if (libsumo::Simulation::isLoaded()) {
        releaseSession();
        throw cRuntimeError("A libsumo simulation is already loaded in this process");
    }
    try {
        libsumo::Simulation::start({"sumo", "-c", options.configuration, "--seed", std::to_string(options.seed),
            "--no-step-log", "true", "--duration-log.disable", "true"});
        return {libsumo::Simulation::getTime(), libsumo::Simulation::getDeltaT()};
    }
    catch (...) {
        close();
        throw;
    }
}

void SumoEmbeddedSession::checkOpen(const char *operation) const
{
    if (!ownsSession())
        throw cRuntimeError("Cannot %s with a closed libsumo session", operation);
}

SumoObservation SumoEmbeddedSession::advance(bool observeVehicleLanes)
{
    checkOpen("advance");
    return readSumoObservation<libsumo::Simulation, libsumo::Vehicle>(libsumo::INVALID_DOUBLE_VALUE, observeVehicleLanes);
}

std::string SumoEmbeddedSession::getVehicleTypeId(const std::string& id)
{
    checkOpen("read vehicle type");
    return libsumo::Vehicle::getTypeID(id);
}

SumoPedestrianObservation SumoEmbeddedSession::readPedestrianObservation()
{
    checkOpen("read pedestrians");
    return readSumoPedestrianObservation<libsumo::Simulation, libsumo::Person>(
        libsumo::INVALID_DOUBLE_VALUE, libsumo::STAGE_WALKING, libsumo::STAGE_WAITING);
}

void SumoEmbeddedSession::setSpeed(const std::string& id, std::optional<double> speed)
{
    checkOpen("set speed");
    libsumo::Vehicle::setSpeed(id, speed.value_or(-1));
}

std::string SumoEmbeddedSession::getTrafficLightState(const std::string& id)
{
    checkOpen("read traffic lights");
    return libsumo::TrafficLight::getRedYellowGreenState(id);
}

SumoSignalTiming SumoEmbeddedSession::getTrafficLightTiming(const std::string& id)
{
    checkOpen("read traffic light timing");
    return {libsumo::TrafficLight::getProgram(id), libsumo::TrafficLight::getPhase(id), libsumo::TrafficLight::getNextSwitch(id)};
}

SumoLaneAreaCounts SumoEmbeddedSession::getLaneAreaCounts(const std::string& id)
{
    checkOpen("read lane-area detector");
    return {libsumo::LaneArea::getLastStepVehicleNumber(id), libsumo::LaneArea::getLastStepHaltingNumber(id)};
}

void SumoEmbeddedSession::setRoute(const std::string& id, const std::vector<std::string>& edges)
{
    checkOpen("set route");
    libsumo::Vehicle::setRoute(id, edges);
}

void SumoEmbeddedSession::setTrafficLightPhase(const std::string& id, int phaseIndex)
{
    checkOpen("set traffic light phase");
    libsumo::TrafficLight::setPhase(id, phaseIndex);
}

void SumoEmbeddedSession::close() noexcept
{
    if (!ownsSession())
        return;
    try {
        if (libsumo::Simulation::isLoaded())
            libsumo::Simulation::close();
    }
    catch (const std::exception& error) {
        EV_WARN << "Embedded SUMO shutdown failed: " << error.what() << endl;
    }
    releaseSession();
}

} // namespace inet
