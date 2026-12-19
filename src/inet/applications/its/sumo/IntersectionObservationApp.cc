//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>

#include "inet/applications/its/MapemService.h"
#include "inet/applications/its/SpatemService.h"
#include "inet/common/ModuleAccess.h"
#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

/**
 * Vehicle-side observer correlating received MAPEM topologies and SPATEM signal states.
 *
 * Subscribes to MapemService and SpatemService reception signals for a configured
 * roadside station and ingress-to-egress lane pair, emitting movement phase,
 * timing bound, and observation age signals while managing staleness expiry.
 */
class IntersectionObservationApp : public SimpleModule, public cListener
{
  private:
    static const simsignal_t movementPhaseSignal;          ///< Emitted with the observed MovementPhase code or -1 when unknown/stale.
    static const simsignal_t movementTimingBoundSignal;    ///< Emitted with the minimum phase end simulation time or -1 s.
    static const simsignal_t movementObservationAgeSignal; ///< Emitted with the age of the SPATEM observation or -1 s.
    static const simsignal_t speedAdviceSignal;

    opp_component_ptr<MapemService> mapem;   ///< Local MapemService module providing decoded intersection topologies.
    opp_component_ptr<SpatemService> spatem; ///< Local SpatemService module providing decoded signal phase updates.
    uint32_t sourceStationId = 0;            ///< Target RSU station ID whose MAPEM/SPATEM messages are observed.
    uint8_t ingressLane = 0;                 ///< Configured ingress lane ID [1, 254] of the observed movement.
    uint8_t egressLane = 0;                  ///< Configured egress lane ID [1, 254] of the observed movement.
    int64_t utcOriginMilliseconds = 0;       ///< UTC millisecond timestamp corresponding to simulation time zero.
    simtime_t maxAge;                        ///< Maximum allowed age before a SPATEM observation is treated as stale.
    std::optional<its::Mapem> topology;      ///< Most recently received MAPEM topology from @c sourceStationId.
    std::optional<its::Spatem> phases;       ///< Most recently accepted SPATEM state from @c sourceStationId.
    cMessage *expiry = nullptr;              ///< Self-message scheduled at @c maxAge after the latest SPATEM publication.
    opp_component_ptr<SumoMobility> mobility;
    opp_component_ptr<SumoScenarioManager> manager;
    opp_component_ptr<cModule> stepSource;
    std::string lightId;
    int linkIndex = -1;
    bool perfectTiming = false;
    double approachSpeed = 0;
    bool advising = false;

    /**
     * Resolves service modules, validates observation parameters, and subscribes to MAPEM/SPATEM signals.
     */
    void initialize() override
    {
        SimpleModule::initialize();
        mapem = getModuleFromPar<MapemService>(par("mapemModule"), this);
        spatem = getModuleFromPar<SpatemService>(par("spatemModule"), this);
        const auto station = par("sourceStationId").intValue();
        const auto ingress = par("ingressLane").intValue();
        const auto egress = par("egressLane").intValue();
        maxAge = par("maxSpatemAge");
        utcOriginMilliseconds = par("utcOriginMilliseconds").intValue();
        if (station < 0 || station > UINT32_MAX || ingress < 1 || ingress > 254 || egress < 1 || egress > 254 || maxAge <= SIMTIME_ZERO)
            throw cRuntimeError("Invalid intersection observer parameters");
        its::Spatem().setPublicationTime(utcOriginMilliseconds);
        sourceStationId = station;
        ingressLane = ingress;
        egressLane = egress;
        expiry = new cMessage("expireIntersectionObservation");
        mapem->subscribe(MapemService::mapemReceivedSignal, this);
        spatem->subscribe(SpatemService::spatemReceivedSignal, this);
        if (par("speedAdviceEnabled").boolValue()) {
            mobility = getModuleFromPar<SumoMobility>(par("mobilityModule"), this);
            manager = getModuleFromPar<SumoScenarioManager>(par("managerModule"), this);
            lightId = par("lightId").stdstringValue();
            const auto link = par("linkIndex").intValue();
            perfectTiming = par("perfectTiming");
            approachSpeed = par("approachSpeed");
            if (lightId.empty() || link < 0 || link > INT_MAX || !std::isfinite(approachSpeed) || approachSpeed <= 0 ||
                !manager->par("observeVehicleLanes").boolValue() || (perfectTiming && !manager->par("observeTrafficLightTiming").boolValue()))
                throw cRuntimeError("Speed advice requires a SUMO light, link, positive approach speed and approach/timing observations");
            linkIndex = link;
            // Dynamic vehicles join and leave while the manager notifies its
            // own listeners. Subscribe one level up to leave that list intact.
            stepSource = manager->getParentModule();
            stepSource->subscribe(SumoScenarioManager::stepCompletedSignal, this);
        }
    }

    /**
     * Converts a SPATEM publication timestamp into simulation time relative to @c utcOriginMilliseconds.
     *
     * @param message Decoded SPATEM message.
     * @return Publication timestamp expressed in simulation time.
     */
    simtime_t creationTime(const its::Spatem& message) const
    {
        return SimTime(message.getPublicationTime() - utcOriginMilliseconds, SIMTIME_MS);
    }

    /**
     * Looks up the SignalMovement matching the configured ingress/egress lanes in the active topology and phases.
     *
     * @return Pointer to the matching SignalMovement in @c phases, or nullptr if unavailable, mismatched, or expired.
     */
    const its::SignalMovement *findMovement() const
    {
        if (!topology || !phases || !(topology->intersection == phases->intersection) ||
            topology->geometryRevision != phases->geometryRevision || simTime() >= creationTime(*phases) + maxAge)
            return nullptr;
        for (const auto& lane : topology->lanes) {
            if (lane.id != ingressLane)
                continue;
            for (const auto& connection : lane.connections) {
                if (connection.egressLane != egressLane)
                    continue;
                const auto movement = std::find_if(phases->movements.begin(), phases->movements.end(), [&](const auto& value) {
                    return value.group == connection.signalGroup;
                });
                return movement == phases->movements.end() ? nullptr : &*movement;
            }
        }
        return nullptr;
    }

    /**
     * Emits movementPhaseSignal, movementTimingBoundSignal, and movementObservationAgeSignal for the current state.
     */
    void publishObservation()
    {
        const auto movement = findMovement();
        const bool known = movement && movement->phase != its::MovementPhase::Unavailable;
        const auto endTime = known ? phases->getMinEndTime(*movement) : std::nullopt;
        emit(movementPhaseSignal, known ? static_cast<intval_t>(movement->phase) : -1);
        emit(movementTimingBoundSignal, endTime ? SimTime(*endTime - utcOriginMilliseconds, SIMTIME_MS) : SimTime(-1));
        emit(movementObservationAgeSignal, known ? simTime() - creationTime(*phases) : SimTime(-1));
        if (!perfectTiming)
            updateSpeedAdvice();
    }

    std::optional<simtime_t> getRedEnd() const
    {
        if (perfectTiming) {
            const auto& snapshot = manager->getSnapshot();
            const auto state = snapshot.trafficLights.find(lightId);
            const auto timing = snapshot.trafficLightTiming.find(lightId);
            if (state == snapshot.trafficLights.end() || timing == snapshot.trafficLightTiming.end() ||
                static_cast<size_t>(linkIndex) >= state->second.size())
                throw cRuntimeError("Missing signal or timing for '%s' link %d", lightId.c_str(), linkIndex);
            return state->second[linkIndex] == 'r' ? timing->second.nextSwitch : std::nullopt;
        }
        const auto movement = findMovement();
        if (!movement || movement->phase != its::MovementPhase::StopAndRemain)
            return std::nullopt;
        const auto endTime = phases->getMinEndTime(*movement);
        return endTime ? std::optional<simtime_t>(SimTime(*endTime - utcOriginMilliseconds, SIMTIME_MS)) : std::nullopt;
    }

    void updateSpeedAdvice()
    {
        if (!mobility || !mobility->hasLiveSample())
            return;
        const auto approach = mobility->getApproach();
        const auto endTime = getRedEnd();
        if (endTime && *endTime > simTime() &&
            approach && approach->signal && approach->signal->id == lightId &&
            approach->signal->linkIndex == linkIndex && std::isfinite(approach->signal->distance) &&
            approach->signal->distance > 0) {
            // Use distance and time from the same SUMO sample. A packet
            // delivered between steps must not manufacture a speed change.
            const double speed = approach->signal->distance / (*endTime - manager->getSnapshot().time).dbl();
            if (speed < std::min(mobility->getMaxSpeed(), approachSpeed)) {
                mobility->requestSpeedLimit(this, speed);
                advising = true;
                emit(speedAdviceSignal, speed);
                return;
            }
        }
        if (advising) {
            mobility->releaseSpeedLimit(this);
            advising = false;
            emit(speedAdviceSignal, -1.0);
        }
    }

    /**
     * Re-evaluates and emits stale observation signals when the SPATEM expiry timer fires.
     *
     * @param message Expiry self-message.
     */
    void handleMessage(cMessage *message) override
    {
        ASSERT(message == expiry);
        publishObservation();
    }

    /**
     * Updates cached MAPEM or SPATEM state from received infrastructure message signals and emits observations.
     *
     * @param signal Signal identifier (mapemReceivedSignal or spatemReceivedSignal).
     * @param details InfrastructureMessageIndication wrapper carrying the decoded MAPEM or SPATEM.
     */
    void receiveSignal(cComponent *, simsignal_t signal, cObject *, cObject *details) override
    {
        Enter_Method_Silent();
        if (signal == MapemService::mapemReceivedSignal) {
            const auto& map = check_and_cast<its::InfrastructureMessageIndication<its::Mapem> *>(details)->message;
            if (map.stationId != sourceStationId)
                return;
            topology = map;
        }
        else {
            const auto& state = check_and_cast<its::InfrastructureMessageIndication<its::Spatem> *>(details)->message;
            const auto published = creationTime(state);
            if (state.stationId != sourceStationId || published < SIMTIME_ZERO || published > simTime() ||
                simTime() >= published + maxAge || (phases && state.getPublicationTime() <= phases->getPublicationTime()))
                return;
            phases = state;
            rescheduleAt(published + maxAge, expiry);
        }
        publishObservation();
    }

    void receiveSignal(cComponent *source, simsignal_t signal, const SimTime&, cObject *) override
    {
        Enter_Method_Silent();
        if (signal == SumoScenarioManager::stepCompletedSignal && source == manager)
            updateSpeedAdvice();
    }

  public:
    ~IntersectionObservationApp() override
    {
        if (mapem)
            mapem->unsubscribe(MapemService::mapemReceivedSignal, this);
        if (spatem)
            spatem->unsubscribe(SpatemService::spatemReceivedSignal, this);
        if (stepSource)
            stepSource->unsubscribe(SumoScenarioManager::stepCompletedSignal, this);
        if (advising && mobility && mobility->hasLiveSample())
            mobility->releaseSpeedLimit(this);
        cancelAndDelete(expiry);
    }
};

Define_Module(IntersectionObservationApp);

const simsignal_t IntersectionObservationApp::movementPhaseSignal = registerSignal("movementPhase");
const simsignal_t IntersectionObservationApp::movementTimingBoundSignal = registerSignal("movementTimingBound");
const simsignal_t IntersectionObservationApp::movementObservationAgeSignal = registerSignal("movementObservationAge");
const simsignal_t IntersectionObservationApp::speedAdviceSignal = registerSignal("speedAdvice");

} // namespace inet
