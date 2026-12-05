//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/mobility/sumo/SumoMobility.h"

#include "inet/common/ModuleAccess.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

Define_Module(SumoMobility);

void SumoMobility::initialize(int stage)
{
    MobilityBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        maxSpeed = par("maxSpeed");
        if (!std::isfinite(maxSpeed) || maxSpeed < 0)
            throw cRuntimeError("SUMO mobility requires a finite nonnegative maxSpeed");
        if (!std::isfinite(par("initialHeading").doubleValue()))
            throw cRuntimeError("SUMO mobility requires a finite initialHeading");
        auto manager = getModuleFromPar<SumoScenarioManager>(par("sumoManagerModule"), this);
        manager->bindMobility(par("vehicleId").stdstringValue(), *this);
    }
}

bool SumoMobility::updateFromSnapshot(const SumoVehicleState *state)
{
    Coord position = lastPosition;
    Quaternion orientation = lastOrientation;
    Coord newVelocity = Coord::ZERO;
    Coord newAcceleration = Coord::ZERO;
    if (state != nullptr) {
        position = state->position;
        orientation = Quaternion(EulerAngles(deg(90 - state->heading), rad(0), rad(0)));
        Coord forward = orientation.rotate(Coord::X_AXIS);
        newVelocity = forward * state->speed;
        newAcceleration = forward * state->acceleration;
    }
    bool changed = position != lastPosition || orientation != lastOrientation ||
        newVelocity != velocity || newAcceleration != acceleration;
    lastPosition = position;
    lastOrientation = orientation;
    velocity = newVelocity;
    acceleration = newAcceleration;
    return changed;
}

void SumoMobility::handleSelfMessage(cMessage *message)
{
    throw cRuntimeError("Unexpected SUMO mobility message '%s'", message->getName());
}

} // namespace inet
