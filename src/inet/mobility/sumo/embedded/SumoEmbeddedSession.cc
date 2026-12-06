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

SumoObservation SumoEmbeddedSession::advance()
{
    if (!ownsSession())
        throw cRuntimeError("Cannot advance a closed libsumo session");
    return readSumoObservation<libsumo::Simulation, libsumo::Vehicle>(libsumo::INVALID_DOUBLE_VALUE);
}

void SumoEmbeddedSession::setSpeed(const std::string& id, std::optional<double> speed)
{
    if (!ownsSession())
        throw cRuntimeError("Cannot set speed through a closed libsumo session");
    libsumo::Vehicle::setSpeed(id, speed.value_or(-1));
}

std::string SumoEmbeddedSession::getTrafficLightState(const std::string& id)
{
    if (!ownsSession())
        throw cRuntimeError("Cannot read traffic lights through a closed libsumo session");
    return libsumo::TrafficLight::getRedYellowGreenState(id);
}

std::optional<double> SumoEmbeddedSession::getTrafficLightNextSwitch(const std::string& id)
{
    if (!ownsSession())
        throw cRuntimeError("Cannot read traffic lights through a closed libsumo session");
    return libsumo::TrafficLight::getNextSwitch(id);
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
