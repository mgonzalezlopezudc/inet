// SPDX-License-Identifier: LGPL-3.0-or-later

#include <cmath>
#include <vector>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/applications/ranging/exchange/FusedPositionEstimate.h"
#include "inet/common/ModuleAccess.h"
#include "inet/mobility/single/CooperativeWaypointMobility.h"

namespace inet {

/**
 * Guides a point vehicle using only navigation estimates and mission waypoints.
 * The mobility actuator applies relative displacements in the mission frame.
 */
class UnderwaterWaypointController : public ApplicationBase, public cListener
{
  private:
    enum State { WAITING_ESTIMATE = 0, HOLD_UNCERTAINTY = 1, NAVIGATING = 2, COMPLETE = 3, STOPPED = 4 };
    CooperativeWaypointMobility *mobility = nullptr;
    cMessage *expiryTimer = nullptr;
    std::vector<Coord> waypoints;
    size_t nextWaypoint = 0;
    State state = STOPPED;
    bool useUncertainty = true;
    bool uncertaintyHold = true;
    simtime_t maxEstimateAge;
    double holdThreshold, resumeThreshold, tolerance, uncertaintyMultiplier, maxStep;
    std::string frameId;

    void changeState(State next) {
        if (state != next) {
            state = next;
            emit(registerSignal("navigationState"), static_cast<long>(state));
        }
    }

    void command(const Coord& displacement) {
        emit(registerSignal("commandX"), displacement.x);
        emit(registerSignal("commandY"), displacement.y);
        emit(registerSignal("commandZ"), displacement.z);
        if (displacement == Coord::ZERO)
            mobility->hold();
        else
            mobility->moveBy(displacement);
    }

    void waitForEstimate() {
        uncertaintyHold = useUncertainty;
        changeState(WAITING_ESTIMATE);
        command(Coord::ZERO);
    }

    void stopNavigation() {
        cancelEvent(expiryTimer);
        changeState(STOPPED);
        command(Coord::ZERO);
    }

  protected:
    using cListener::finish;
    using cListener::receiveSignal;

    virtual void initialize(int stage) override {
        ApplicationBase::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            auto values = check_and_cast<cValueArray *>(par("waypoints").objectValue());
            if (values->size() == 0 || values->size() % 3 != 0)
                throw cRuntimeError("Expected one or more Cartesian waypoint triples");
            for (int i = 0; i < values->size(); i += 3) {
                Coord waypoint(values->get(i).doubleValue(), values->get(i + 1).doubleValue(), values->get(i + 2).doubleValue());
                if (!std::isfinite(waypoint.x) || !std::isfinite(waypoint.y) || !std::isfinite(waypoint.z))
                    throw cRuntimeError("Waypoint coordinates must be finite");
                waypoints.push_back(waypoint);
            }
            frameId = par("frameId").stdstringValue();
            maxEstimateAge = par("maxEstimateAge");
            useUncertainty = par("useUncertainty");
            holdThreshold = par("holdThreshold");
            resumeThreshold = par("resumeThreshold");
            tolerance = par("arrivalTolerance");
            uncertaintyMultiplier = par("arrivalUncertaintyMultiplier");
            maxStep = par("maxCommandDistance");
            if (frameId.empty() || maxEstimateAge <= SIMTIME_ZERO ||
                !std::isfinite(holdThreshold) || !std::isfinite(resumeThreshold) || resumeThreshold < 0 || holdThreshold <= resumeThreshold ||
                !std::isfinite(tolerance) || tolerance <= 0 ||
                !std::isfinite(uncertaintyMultiplier) || uncertaintyMultiplier < 0 ||
                !std::isfinite(maxStep) || maxStep <= 0)
                throw cRuntimeError("Invalid waypoint navigation parameters");
            expiryTimer = new cMessage("navigation estimate expiry");
            expiryTimer->setSchedulingPriority(1);
        }
        else if (stage == INITSTAGE_TRANSPORT_LAYER) {
            mobility = check_and_cast<CooperativeWaypointMobility *>(getModuleByPath(par("mobilityModule")));
            auto fusion = getModuleByPath(par("fusionModule"));
            if (getContainingNode(mobility) != getContainingNode(this) || getContainingNode(fusion) != getContainingNode(this) ||
                !fusion->hasPar("frameId") || fusion->par("frameId").stdstringValue() != frameId)
                throw cRuntimeError("Navigation requires a same-node actuator and position estimator in the mission frame");
            fusion->subscribe("positionEstimate", this);
        }
    }

    virtual void handleStartOperation(LifecycleOperation *operation) override {
        if (nextWaypoint == waypoints.size())
            changeState(COMPLETE);
        else
            waitForEstimate();
    }

    virtual void handleStopOperation(LifecycleOperation *operation) override { stopNavigation(); }
    virtual void handleCrashOperation(LifecycleOperation *operation) override { stopNavigation(); }

    virtual void handleMessageWhenUp(cMessage *message) override {
        if (message != expiryTimer)
            throw cRuntimeError("Unexpected navigation message");
        waitForEstimate();
    }

    virtual void receiveSignal(cComponent *source, simsignal_t signal, cObject *object, cObject *details) override {
        if (!isUp() || nextWaypoint == waypoints.size())
            return;
        Enter_Method_Silent();
        const auto estimate = check_and_cast<const FusedPositionEstimate *>(object);
        const auto& position = estimate->getPosition();
        double uncertainty = estimate->getUncertainty();
        cancelEvent(expiryTimer);
        if (estimate->getFrameId() != frameId || estimate->getTimestamp() > simTime() ||
            simTime() - estimate->getTimestamp() >= maxEstimateAge ||
            !std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z) ||
            !std::isfinite(uncertainty) || uncertainty < 0) {
            waitForEstimate();
            return;
        }
        if (maxEstimateAge > SimTime::getMaxTime() - estimate->getTimestamp())
            throw cRuntimeError("Navigation estimate expiry exceeds simulation range");
        scheduleAt(estimate->getTimestamp() + maxEstimateAge, expiryTimer);
        if (useUncertainty) {
            if (uncertainty >= holdThreshold)
                uncertaintyHold = true;
            else if (uncertainty <= resumeThreshold)
                uncertaintyHold = false;
        }
        Coord displacement = waypoints[nextWaypoint] - position;
        double distance = displacement.length();
        double margin = useUncertainty ? uncertaintyMultiplier * uncertainty : 0;
        emit(registerSignal("decisionWaypoint"), static_cast<long>(nextWaypoint));
        emit(registerSignal("estimatedDistance"), distance);
        emit(registerSignal("arrivalMargin"), margin);
        if (uncertaintyHold) {
            changeState(HOLD_UNCERTAINTY);
            command(Coord::ZERO);
            return;
        }
        if (distance + margin <= tolerance) {
            emit(registerSignal("completedWaypoint"), static_cast<long>(nextWaypoint));
            ++nextWaypoint;
            if (nextWaypoint == waypoints.size()) {
                cancelEvent(expiryTimer);
                changeState(COMPLETE);
                command(Coord::ZERO);
                return;
            }
            displacement = waypoints[nextWaypoint] - position;
            distance = displacement.length();
        }
        changeState(NAVIGATING);
        if (distance > maxStep)
            displacement *= maxStep / distance;
        command(displacement);
    }

    virtual void preDelete(cComponent *root) override {
        unsubscribeAll();
        ApplicationBase::preDelete(root);
    }

  public:
    virtual ~UnderwaterWaypointController() {
        unsubscribeAll();
        cancelAndDelete(expiryTimer);
    }
};

Define_Module(UnderwaterWaypointController);

} // namespace inet
