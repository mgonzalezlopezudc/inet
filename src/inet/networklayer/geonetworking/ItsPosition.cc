//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/networklayer/geonetworking/ItsPosition.h"

#include <cmath>

#include "inet/common/ModuleAccess.h"

namespace inet {

Define_Module(ItsPosition);

void ItsPosition::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        mobility = getModuleFromPar<IMobility>(par("mobilityModule"), this);
        coordinateSystem = getModuleFromPar<IGeographicCoordinateSystem>(par("coordinateSystemModule"), this);
        epochMilliseconds = par("epochMilliseconds").intValue();
        if (epochMilliseconds < 0)
            throw cRuntimeError("ITS timestamp at the simulation origin must be nonnegative");
    }
}

int64_t ItsPosition::getTimestamp() const
{
    Enter_Method_Silent();
    // ETSI TS 102 894-2 TimestampIts and TS 103 836-4-1 V2.2.1, 9.5.2.
    return epochMilliseconds + simTime().inUnit(SIMTIME_MS);
}

simtime_t ItsPosition::toSimulationTime(int64_t timestamp) const
{
    Enter_Method_Silent();
    if (timestamp < INT64_MIN + epochMilliseconds)
        throw cRuntimeError("ITS timestamp offset is below the signed millisecond range");
    const auto offset = timestamp - epochMilliseconds;
    // Reject oversized offsets before SimTime scales milliseconds to finer ticks.
    // A signed multiply can already have overflowed by the time it is checked.
    if (SimTime::getScaleExp() < SIMTIME_MS) {
        const auto limit = SimTime::getMaxTime().inUnit(SIMTIME_MS);
        if (offset > limit || offset < -limit)
            throw cRuntimeError("ITS timestamp outside the simulation time range");
    }
    return SimTime(offset, SIMTIME_MS);
}

ItsPositionSample ItsPosition::sample() const
{
    Enter_Method_Silent();
    const auto scene = mobility->getCurrentPosition();
    // Emit at the provider read, independently of any facilities service.
    const_cast<ItsPosition *>(this)->emit(registerSignal("positionSampledX"), scene.x);
    const auto velocity = mobility->getCurrentVelocity();
    const auto geo = coordinateSystem->computeGeographicCoordinate(scene);
    double heading = 0;
    if (velocity.x != 0 || velocity.y != 0) {
        const auto ahead = coordinateSystem->computeGeographicCoordinate(scene + velocity);
        const auto east = std::remainder((ahead.longitude - geo.longitude).get<deg>(), 360.0) * std::cos(geo.latitude.get<rad>());
        const auto north = (ahead.latitude - geo.latitude).get<deg>();
        heading = std::fmod(std::atan2(east, north) * 180.0 / M_PI + 360.0, 360.0);
    }
    return {getTimestamp(), scene, geo, std::hypot(velocity.x, velocity.y), heading};
}

Coord ItsPosition::toScene(const GeoCoord& position) const
{
    Enter_Method_Silent();
    return coordinateSystem->computeSceneCoordinate(position);
}

} // namespace inet
