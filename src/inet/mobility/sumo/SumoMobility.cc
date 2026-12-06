//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/mobility/sumo/SumoMobility.h"

#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

Define_Module(SumoMobility);

SumoMobility::~SumoMobility()
{
    unbind();
}

void SumoMobility::initialize(int stage)
{
    MobilityBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        maxSpeed = par("maxSpeed");
        if (!std::isfinite(maxSpeed) || maxSpeed < 0)
            throw cRuntimeError("SUMO mobility requires a finite nonnegative maxSpeed");
        if (!std::isfinite(par("initialHeading").doubleValue()))
            throw cRuntimeError("SUMO mobility requires a finite initialHeading");
        vehicleId = par("vehicleId").stdstringValue();
        manager.reference(this, "sumoManagerModule", true);
        manager->bindMobility(vehicleId, *this);
    }
}

void SumoMobility::initializePosition()
{
    const auto& vehicles = manager->getSnapshot().vehicles;
    auto sample = vehicles.find(vehicleId);
    if (sample == vehicles.end()) {
        MobilityBase::initializePosition();
        return;
    }

    updateFromSnapshot(&sample->second);
    checkPosition();
    emitMobilityStateChangedSignal();
}

void SumoMobility::unbind()
{
    if (manager)
        manager->unbindMobility(vehicleId, *this);
}

void SumoMobility::requestSpeed(double speed)
{
    Enter_Method_Silent();
    manager->requestSpeed(*this, speed);
}

void SumoMobility::releaseSpeedControl()
{
    Enter_Method_Silent();
    manager->requestSpeed(*this, std::nullopt);
}

bool SumoMobility::hasLiveSample() const
{
    return manager && manager->findBoundVehicle(*this) != nullptr;
}

std::optional<SumoVehicleApproach> SumoMobility::getApproach() const
{
    const auto *vehicle = manager ? manager->findBoundVehicle(*this) : nullptr;
    return vehicle ? vehicle->approach : std::nullopt;
}

void SumoMobility::requestRoute(const std::vector<std::string>& edges)
{
    Enter_Method_Silent();
    manager->requestRoute(*this, edges);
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
