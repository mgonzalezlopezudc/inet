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
    setSpeedTarget(-1, speed);
}

void SumoMobility::releaseSpeedControl()
{
    Enter_Method_Silent();
    setSpeedTarget(-1, std::nullopt);
}

std::optional<double> SumoMobility::effectiveSpeed() const
{
    std::optional<double> target;
    for (const auto& entry : speedLimits)
        if (!target || entry.second < *target)
            target = entry.second;
    return target;
}

void SumoMobility::setSpeedTarget(int ownerId, std::optional<double> speed)
{
    if (speed && (!std::isfinite(*speed) || *speed < 0))
        throw cRuntimeError("SUMO target speed must be finite and nonnegative");
    if (!hasLiveSample()) {
        if (!speed && ownerId >= 0) {
            speedLimits.erase(ownerId);
            return;
        }
        throw cRuntimeError("SUMO speed control needs a live sample");
    }

    // Preserve every ordered command for clients of the original API alone.
    const bool directOnly = ownerId == -1 && (speedLimits.empty() || speedLimits.rbegin()->first == -1);
    const auto old = effectiveSpeed();
    if (speed)
        speedLimits[ownerId] = *speed;
    else
        speedLimits.erase(ownerId);
    if (const auto target = effectiveSpeed(); directOnly || target != old) {
        manager->requestSpeed(*this, target);
        const auto owner = ownerId < 0 ? nullptr : getSimulation()->getModule(ownerId);
        EV_DETAIL << "SUMO requested speed " << vehicleId << " " << target.value_or(-1)
                  << " owner=" << (owner ? owner->getFullPath() : "direct") << endl;
    }
}

void SumoMobility::requestSpeedLimit(cModule *owner, double speed)
{
    Enter_Method_Silent();
    if (!owner)
        throw cRuntimeError("Missing SUMO speed limit owner");
    setSpeedTarget(owner->getId(), speed);
}

void SumoMobility::releaseSpeedLimit(cModule *owner)
{
    Enter_Method_Silent();
    if (!owner)
        throw cRuntimeError("Missing SUMO speed limit owner");
    setSpeedTarget(owner->getId(), std::nullopt);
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
    if (!state)
        speedLimits.clear();
    else {
        const auto old = effectiveSpeed();
        for (auto it = speedLimits.begin(); it != speedLimits.end(); )
            if (it->first >= 0 && !getSimulation()->getModule(it->first))
                it = speedLimits.erase(it);
            else
                ++it;
        if (const auto target = effectiveSpeed(); target != old)
            manager->requestSpeed(*this, target);
    }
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
