// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <cmath>
#include <memory>

#include "inet/common/lifecycle/ILifecycle.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/mobility/base/MobilityBase.h"
#include "inet/mobility/contract/UnderwaterMissionPhase.h"
#include "inet/mobility/single/UnderwaterSampleCompletion_m.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Executes a prevalidated approach, sampling dwell and departure in one local Cartesian frame.
 */
class UnderwaterMissionMobility : public MobilityBase, public ILifecycle
{
  private:
    using Phase = UnderwaterMissionPhase;
    static const simsignal_t sampleRequestedSignal;
    static const simsignal_t phaseChangedSignal;
    static constexpr int64_t SAMPLE_REQUEST_ID = 1; // One dwell per module lifetime.
    static constexpr short PHASE_PRIORITY = 1; // Ordinary local completions and lifecycle operations run first.

    Coord startPosition, samplePosition, completedPosition, timedOutPosition;
    simtime_t approachDuration, dwellDuration, completedLegDuration, timedOutLegDuration;
    cMessage *phaseTimer = nullptr;
    Phase phase = Phase::PARKED;
    bool sampleCompleted = false;
    simtime_t legStart, legEnd;
    Coord legTarget;
    Coord velocity = Coord::ZERO;
    Coord sampledPosition;
    double maxSpeed = 0;

    Coord readPosition(const char *parameter);
    Coord positionAt(simtime_t time) const;
    bool isMoving() const { return phase == Phase::APPROACH || phase == Phase::DEPARTURE; }
    void startLeg(Phase next, const Coord& target, simtime_t duration);
    void park();
    void emitPhaseChanged();

  protected:
    virtual void initialize(int stage) override;
    virtual void initializePosition() override;
    virtual void handleMessage(cMessage *message) override;
    virtual void handleSelfMessage(cMessage *message) override;

  public:
    virtual ~UnderwaterMissionMobility() { cancelAndDelete(phaseTimer); }
    virtual bool handleOperationStage(LifecycleOperation *operation, IDoneCallback *callback) override;
    virtual double getMaxSpeed() const override { return maxSpeed; }
    virtual const Coord& getCurrentPosition() override
    {
        sampledPosition = positionAt(simTime());
        return sampledPosition;
    }
    virtual const Coord& getCurrentVelocity() override { return velocity; }
    virtual const Coord& getCurrentAcceleration() override { return Coord::ZERO; }
    virtual const Quaternion& getCurrentAngularPosition() override { return lastOrientation; }
    virtual const Quaternion& getCurrentAngularVelocity() override { return Quaternion::IDENTITY; }
    virtual const Quaternion& getCurrentAngularAcceleration() override { return Quaternion::IDENTITY; }
};

Define_Module(UnderwaterMissionMobility);

const simsignal_t UnderwaterMissionMobility::sampleRequestedSignal = cComponent::registerSignal("sampleRequested");
const simsignal_t UnderwaterMissionMobility::phaseChangedSignal = cComponent::registerSignal(UNDERWATER_MISSION_PHASE_CHANGED);

Coord UnderwaterMissionMobility::readPosition(const char *parameter)
{
    const auto values = check_and_cast<cValueArray *>(par(parameter).objectValue());
    if (values->size() != 3)
        throw cRuntimeError("%s requires three coordinates in metres", parameter);
    const Coord position(values->get(0).doubleValue(), values->get(1).doubleValue(), values->get(2).doubleValue());
    if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) ||
        !(constraintAreaMin.x <= position.x && position.x <= constraintAreaMax.x &&
          constraintAreaMin.y <= position.y && position.y <= constraintAreaMax.y &&
          constraintAreaMin.z <= position.z && position.z <= constraintAreaMax.z))
        throw cRuntimeError("%s is outside the mission constraint area or has nonfinite coordinates", parameter);
    return position;
}

void UnderwaterMissionMobility::initialize(int stage)
{
    MobilityBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        startPosition = readPosition("startPosition");
        samplePosition = readPosition("samplePosition");
        completedPosition = readPosition("completedPosition");
        timedOutPosition = readPosition("timedOutPosition");
        approachDuration = par("approachDuration");
        dwellDuration = par("dwellDuration");
        completedLegDuration = par("completedLegDuration");
        timedOutLegDuration = par("timedOutLegDuration");
        if (std::min({approachDuration, dwellDuration, completedLegDuration, timedOutLegDuration}) <= SIMTIME_ZERO)
            throw cRuntimeError("Underwater mission phases must have positive durations");
        const auto limit = SimTime::getMaxTime() - simTime();
        if (approachDuration > limit || dwellDuration > limit - approachDuration ||
            std::max(completedLegDuration, timedOutLegDuration) > limit - approachDuration - dwellDuration)
            throw cRuntimeError("Underwater mission exceeds the simulation time range");
        const auto speed = [](const Coord& from, const Coord& to, simtime_t duration) {
            double result = from.distance(to) / duration.dbl();
            if (!std::isfinite(result) || result <= 0)
                throw cRuntimeError("Underwater mission legs require distinct endpoints and finite positive speed");
            return result;
        };
        maxSpeed = std::max({speed(startPosition, samplePosition, approachDuration),
                             speed(samplePosition, completedPosition, completedLegDuration),
                             speed(samplePosition, timedOutPosition, timedOutLegDuration)});
        phaseTimer = new cMessage("underwater mission phase");
        phaseTimer->setSchedulingPriority(PHASE_PRIORITY);
    }
}

void UnderwaterMissionMobility::initializePosition()
{
    lastPosition = startPosition;
    startLeg(Phase::APPROACH, samplePosition, approachDuration);
}

Coord UnderwaterMissionMobility::positionAt(simtime_t time) const
{
    if (!isMoving())
        return lastPosition;
    if (time >= legEnd)
        return legTarget;
    const double fraction = static_cast<double>((time - legStart).raw()) / (legEnd - legStart).raw();
    return lastPosition + (legTarget - lastPosition) * fraction;
}

void UnderwaterMissionMobility::startLeg(Phase next, const Coord& target, simtime_t duration)
{
    phase = next;
    legStart = simTime();
    legEnd = legStart + duration;
    legTarget = target;
    velocity = (target - lastPosition) / duration.dbl();
    scheduleAt(legEnd, phaseTimer);
    emitPhaseChanged();
}

void UnderwaterMissionMobility::emitPhaseChanged()
{
    emit(phaseChangedSignal, static_cast<intval_t>(phase));
    emitMobilityStateChangedSignal();
}

void UnderwaterMissionMobility::park()
{
    if (phase == Phase::PARKED)
        return;
    lastPosition = positionAt(simTime());
    phase = Phase::PARKED;
    velocity = Coord::ZERO;
    cancelEvent(phaseTimer);
    emitPhaseChanged();
}

void UnderwaterMissionMobility::handleMessage(cMessage *message)
{
    if (!message->arrivedOn("sampleCompletedIn")) {
        MobilityBase::handleMessage(message);
        return;
    }
    std::unique_ptr<cMessage> owner(message);
    const auto completion = check_and_cast<const UnderwaterSampleCompletion *>(message);
    if (phase == Phase::DWELL && !sampleCompleted && completion->getRequestId() == SAMPLE_REQUEST_ID) {
        sampleCompleted = true;
        if (phaseTimer->getArrivalTime() != simTime())
            rescheduleAt(simTime(), phaseTimer);
    }
}

void UnderwaterMissionMobility::handleSelfMessage(cMessage *message)
{
    if (message != phaseTimer)
        throw cRuntimeError("Unexpected underwater mission event");
    switch (phase) {
        case Phase::APPROACH:
            lastPosition = legTarget;
            phase = Phase::DWELL;
            velocity = Coord::ZERO;
            scheduleAfter(dwellDuration, phaseTimer);
            emitPhaseChanged();
            if (phase == Phase::DWELL)
                emit(sampleRequestedSignal, SAMPLE_REQUEST_ID);
            break;
        case Phase::DWELL:
            startLeg(Phase::DEPARTURE, sampleCompleted ? completedPosition : timedOutPosition,
                sampleCompleted ? completedLegDuration : timedOutLegDuration);
            break;
        case Phase::DEPARTURE:
            park();
            break;
        case Phase::PARKED:
            throw cRuntimeError("Unexpected underwater mission timer while parked");
    }
}

bool UnderwaterMissionMobility::handleOperationStage(LifecycleOperation *operation, IDoneCallback *)
{
    Enter_Method("handleOperationStage");
    if ((dynamic_cast<ModuleStopOperation *>(operation) && operation->getCurrentStage() == ModuleStopOperation::STAGE_LOCAL) ||
        (dynamic_cast<ModuleCrashOperation *>(operation) && operation->getCurrentStage() == ModuleCrashOperation::STAGE_CRASH))
        park();
    // A module start has no mission activation semantics.
    return true;
}

} // namespace inet
