// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/mobility/single/CooperativeWaypointMobility.h"

namespace inet {

Define_Module(CooperativeWaypointMobility);

void CooperativeWaypointMobility::initialize(int stage)
{
    MobilityBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto values = check_and_cast<cValueArray *>(par("startPosition").objectValue());
        if (values->size() != 3)
            throw cRuntimeError("Expected three start coordinates");
        startPosition = Coord(values->get(0).doubleValue(), values->get(1).doubleValue(), values->get(2).doubleValue());
        validatePosition(startPosition);
        speed = par("speed");
        if (!(speed > 0) || !std::isfinite(speed))
            throw cRuntimeError("Expected finite positive waypoint speed");
        arrivalTimer = new cMessage("waypoint arrival");
        arrivalTimer->setSchedulingPriority(-1);
        reachedSignal = registerSignal("waypointReached");
    }
}

void CooperativeWaypointMobility::initializePosition()
{
    lastPosition = startPosition;
    lastOrientation = Quaternion::IDENTITY;
    emitMobilityStateChangedSignal();
}

void CooperativeWaypointMobility::validatePosition(const Coord& position) const
{
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) ||
        !(constraintAreaMin.x <= position.x && position.x <= constraintAreaMax.x &&
          constraintAreaMin.y <= position.y && position.y <= constraintAreaMax.y &&
          constraintAreaMin.z <= position.z && position.z <= constraintAreaMax.z))
        throw cRuntimeError("Waypoint lies outside the finite mission region");
}

Coord CooperativeWaypointMobility::positionAt(simtime_t time) const
{
    if (!arrivalTimer->isScheduled())
        return lastPosition;
    if (time >= legEnd)
        return target;
    return lastPosition + velocity * (time - legStart).dbl();
}

const Coord& CooperativeWaypointMobility::getCurrentPosition()
{
    sampledPosition = positionAt(simTime());
    return sampledPosition;
}

void CooperativeWaypointMobility::stopAtCurrentPosition()
{
    lastPosition = positionAt(simTime());
    cancelEvent(arrivalTimer);
    velocity = Coord::ZERO;
}

void CooperativeWaypointMobility::moveTo(const Coord& position)
{
    Enter_Method_Silent();
    validatePosition(position);
    stopAtCurrentPosition();
    target = position;
    auto displacement = target - lastPosition;
    if (displacement == Coord::ZERO) {
        emit(reachedSignal, 1L);
    }
    else {
        double travel = displacement.length() / speed;
        if (!std::isfinite(travel) || travel >= (SimTime::getMaxTime() - simTime()).dbl())
            throw cRuntimeError("Waypoint travel duration exceeds simulation time range");
        simtime_t duration = travel;
        if (duration.dbl() < travel)
            duration += SimTime::fromRaw(1);
        if (duration <= SIMTIME_ZERO)
            duration = SimTime::fromRaw(1);
        legStart = simTime();
        legEnd = legStart + duration;
        velocity = displacement / duration.dbl();
        lastOrientation = Quaternion::rotationFromTo(Coord::X_AXIS, displacement);
        scheduleAt(legEnd, arrivalTimer);
    }
    emitMobilityStateChangedSignal();
}

void CooperativeWaypointMobility::hold()
{
    Enter_Method_Silent();
    stopAtCurrentPosition();
    emitMobilityStateChangedSignal();
}

void CooperativeWaypointMobility::moveBy(const Coord& displacement)
{
    Enter_Method_Silent();
    moveTo(positionAt(simTime()) + displacement);
}

void CooperativeWaypointMobility::handleSelfMessage(cMessage *msg)
{
    ASSERT(msg == arrivalTimer);
    lastPosition = target;
    velocity = Coord::ZERO;
    emitMobilityStateChangedSignal();
    emit(reachedSignal, 1L);
}

CooperativeWaypointMobility::~CooperativeWaypointMobility()
{
    cancelAndDelete(arrivalTimer);
}

} // namespace inet
