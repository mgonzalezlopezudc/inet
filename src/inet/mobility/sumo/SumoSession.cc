//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

std::atomic<SumoSession *> SumoSession::activeSession{nullptr};

void SumoSession::claimSession()
{
    SumoSession *expected = nullptr;
    if (!activeSession.compare_exchange_strong(expected, this))
        throw cRuntimeError("Only one SUMO session can be active in an OMNeT++ process");
}

void SumoSession::releaseSession() noexcept
{
    SumoSession *expected = this;
    activeSession.compare_exchange_strong(expected, nullptr);
}

std::string SumoSession::getVehicleTypeId(const std::string& id)
{
    throw cRuntimeError("SUMO session does not provide the type of vehicle '%s'", id.c_str());
}

SumoPedestrianObservation SumoSession::readPedestrianObservation()
{
    throw cRuntimeError("SUMO session does not provide pedestrian observations");
}

SumoSignalTiming SumoSession::getTrafficLightTiming(const std::string& id)
{
    throw cRuntimeError("SUMO session does not provide timing for traffic light '%s'", id.c_str());
}

SumoLaneAreaCounts SumoSession::getLaneAreaCounts(const std::string& id)
{
    throw cRuntimeError("SUMO session does not provide counts for detector '%s'", id.c_str());
}

void SumoSession::setRoute(const std::string& id, const std::vector<std::string>& edges)
{
    throw cRuntimeError("SUMO session does not support rerouting vehicle '%s'", id.c_str());
}

void SumoSession::setTrafficLightPhase(const std::string& id, int phaseIndex)
{
    throw cRuntimeError("SUMO session does not support setting the phase of traffic light '%s'", id.c_str());
}

} // namespace inet
