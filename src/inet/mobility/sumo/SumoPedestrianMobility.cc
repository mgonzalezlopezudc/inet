//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/mobility/sumo/SumoPedestrianMobility.h"

#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

Define_Module(SumoPedestrianMobility);

SumoPedestrianMobility::~SumoPedestrianMobility()
{
    unbind();
}

void SumoPedestrianMobility::initialize(int stage)
{
    MobilityBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        personId = par("personId").stdstringValue();
        maxSpeed = par("maxSpeed");
        if (!std::isfinite(maxSpeed) || maxSpeed < 0)
            throw cRuntimeError("SUMO pedestrian mobility requires a finite nonnegative maxSpeed");
        if (!std::isfinite(par("initialHeading").doubleValue()))
            throw cRuntimeError("SUMO pedestrian mobility requires a finite initialHeading");
        manager.reference(this, "sumoManagerModule", true);
        manager->bindPedestrianMobility(personId, *this);
    }
}

void SumoPedestrianMobility::initializePosition()
{
    const auto& samples = manager->getSnapshot().pedestrians.samples;
    auto sample = samples.find(personId);
    if (sample == samples.end()) {
        MobilityBase::initializePosition();
        return;
    }
    updateFromSnapshot(&sample->second);
    checkPosition();
    emitMobilityStateChangedSignal();
}

void SumoPedestrianMobility::unbind()
{
    if (manager)
        manager->unbindPedestrianMobility(personId, *this);
}

bool SumoPedestrianMobility::updateFromSnapshot(const SumoPedestrianState *state)
{
    Coord position = lastPosition;
    Quaternion orientation = lastOrientation;
    Coord newVelocity = Coord::ZERO;
    if (state != nullptr) {
        position = state->position;
        orientation = Quaternion(EulerAngles(deg(90 - state->heading), rad(0), rad(0)));
        newVelocity = orientation.rotate(Coord::X_AXIS) * state->speed;
    }
    bool changed = position != lastPosition || orientation != lastOrientation || newVelocity != velocity;
    lastPosition = position;
    lastOrientation = orientation;
    velocity = newVelocity;
    return changed;
}

void SumoPedestrianMobility::handleSelfMessage(cMessage *message)
{
    throw cRuntimeError("Unexpected SUMO pedestrian mobility message '%s'", message->getName());
}

} // namespace inet
