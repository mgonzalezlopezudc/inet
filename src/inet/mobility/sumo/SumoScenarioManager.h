//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSCENARIOMANAGER_H
#define __INET_SUMOSCENARIOMANAGER_H

#include <deque>
#include <memory>
#include <set>
#include <variant>

#include "inet/common/SimpleModule.h"
#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

class SumoMobility;
class SumoPedestrianMobility;

/**
 * Coordinates lock-step synchronization between OMNeT++ and a SUMO traffic simulation.
 *
 * Manages the active SumoSession, advances SUMO at each configured step interval,
 * validates and publishes snapshots, updates bound SumoMobility and
 * SumoPedestrianMobility modules, and submits queued vehicle and signal commands
 * at step boundaries.
 */
class INET_API SumoScenarioManager : public SimpleModule
{
  public:
    /**
     * Signal emitted after each SUMO simulation step snapshot is committed.
     */
    static const simsignal_t stepCompletedSignal;

    /**
     * Active program and phase timing for a traffic light in simulation time units.
     */
    struct TrafficLightTiming {
        std::string programId; ///< Active traffic light program identifier.
        int phaseIndex; ///< Zero-based current phase index.
        std::optional<simtime_t> nextSwitch; ///< Simulation time of the next phase switch, if valid and representable.
    };

    /**
     * Immutable view of the SUMO state committed at the end of a simulation step.
     */
    struct Snapshot {
        simtime_t time; ///< OMNeT++ simulation time corresponding to this snapshot.
        std::map<std::string, SumoVehicleState> vehicles; ///< Active vehicle states keyed by SUMO vehicle ID.
        std::vector<std::string> departed; ///< Sorted list of vehicle IDs that departed in this step.
        std::vector<std::string> arrived; ///< Sorted list of vehicle IDs that arrived in this step.
        std::map<std::string, std::string> trafficLights; ///< Traffic light state strings keyed by controller ID.
        std::map<std::string, TrafficLightTiming> trafficLightTiming; ///< Optional signal timing keyed by controller ID.
        std::map<std::string, SumoLaneAreaCounts> laneAreaCounts; ///< Lane-area detector counts keyed by detector ID.
        SumoPedestrianObservation pedestrians; ///< Pedestrian states and lifecycle events when enabled.
    };

  protected:
    /**
     * Queued command to set or release a vehicle's target speed.
     */
    struct SpeedRequest {
        std::string vehicleId; ///< Target SUMO vehicle identifier.
        std::optional<double> speed; ///< Target speed in m/s, or `std::nullopt` to return control to SUMO.
    };

    /**
     * Queued command to assign a new edge route to a vehicle.
     */
    struct RouteRequest {
        std::string vehicleId; ///< Target SUMO vehicle identifier.
        std::vector<std::string> edges; ///< Ordered edge IDs starting on the vehicle's current edge.
    };

    /**
     * Queued command to switch a traffic light controller's phase if still in the expected state.
     */
    struct PhaseRequest {
        std::string lightId; ///< Target SUMO traffic light controller identifier.
        std::string expectedProgram; ///< Program ID that must still be active when submitted.
        int expectedPhase; ///< Phase index that must still be active when submitted.
        int phaseIndex; ///< Target phase index to activate.
    };

    /**
     * Timestamped traffic control command waiting for the next step boundary.
     */
    struct TrafficRequest {
        simtime_t requestedAt; ///< Simulation time when the command was enqueued.
        std::variant<SpeedRequest, RouteRequest, PhaseRequest> command; ///< Command payload.
    };

    std::unique_ptr<SumoSession> session; ///< Active SUMO backend session.
    Snapshot snapshot; ///< Most recently committed simulation step snapshot.
    std::map<std::string, SumoMobility *> mobilityBindings; ///< Bound vehicle mobility modules keyed by vehicle ID.
    std::map<std::string, SumoPedestrianMobility *> pedestrianMobilityBindings; ///< Bound pedestrian mobility modules keyed by person ID.
    std::deque<TrafficRequest> trafficRequests; ///< FIFO queue of pending vehicle and signal commands.
    std::vector<std::string> trafficLightIds; ///< Sorted list of observed SUMO traffic light controller IDs.
    std::vector<std::string> laneAreaDetectorIds; ///< Sorted list of observed SUMO lane-area detector IDs.
    bool observeVehicleTypes = false; ///< Whether to query SUMO vehicle type IDs for newly departed vehicles.
    bool observeVehicleLanes = false; ///< Whether to collect lane and upcoming-signal approach data per vehicle.
    bool observeTrafficLightTiming = false; ///< Whether to collect program, phase, and next-switch timing per signal.
    simtime_t stepLength; ///< Fixed SUMO step length converted to OMNeT++ simulation time.
    cMessage *stepTimer = nullptr; ///< Self-message scheduled at each SUMO step boundary.

    /**
     * Instantiates the configured SUMO session backend (`"traci"` or `"embedded"`).
     *
     * @return Newly created SumoSession instance.
     */
    virtual std::unique_ptr<SumoSession> createSession() const;

    /**
     * Opens the SUMO session, validates its clock, and schedules the first step timer.
     */
    virtual void initialize() override;

    /**
     * Advances SUMO on each step timer event, updates bound mobility modules, and submits queued requests.
     *
     * @param message Incoming self-message (expected to be `stepTimer`).
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Closes and releases the active SUMO session at simulation end.
     */
    virtual void finish() override;

    /**
     * Validates step timing, teleportation absence, and vehicle state invariants into a Snapshot.
     *
     * @param observation Raw observation returned by SumoSession::advance().
     * @param expectedTime Expected OMNeT++ simulation time for this step.
     * @return Validated Snapshot constructed from the observation.
     */
    Snapshot validateObservation(SumoObservation&& observation, simtime_t expectedTime) const;

    /**
     * Populates optional pedestrian, vehicle type, traffic light, and detector fields in the snapshot.
     *
     * @param next Snapshot being prepared for commit.
     */
    void readOptionalObservations(Snapshot& next);

    /**
     * Checks mobility bounds, commits the snapshot, and updates all bound vehicle and pedestrian mobilities.
     *
     * @param next Validated snapshot to become the active snapshot.
     */
    void commitSnapshot(Snapshot&& next);

    /**
     * Looks up the live vehicle state for an active (non-arrived) vehicle.
     *
     * @param id SUMO vehicle identifier.
     * @return Pointer to the active vehicle state, or `nullptr` if absent.
     */
    const SumoVehicleState *findActiveVehicle(const std::string& id) const;

    /**
     * Flushes queued traffic control commands created before the current snapshot time.
     */
    void submitTrafficRequests();

    /**
     * Submits a queued speed command to the active SUMO session if the vehicle is still live.
     *
     * @param request Speed override or release request.
     */
    void submit(const SpeedRequest& request);

    /**
     * Submits a queued reroute command to the active SUMO session if the vehicle is still on the start edge.
     *
     * @param request Route assignment request.
     */
    void submit(const RouteRequest& request);

    /**
     * Submits a queued traffic light phase command if the expected program/phase matches and has not yet changed.
     *
     * @param request Traffic light phase switch request.
     * @param changedLights Set of controller IDs already switched during this step boundary.
     */
    void submit(const PhaseRequest& request, std::set<std::string>& changedLights);

  public:
    /**
     * Cancels and deletes the internal step timer.
     */
    virtual ~SumoScenarioManager() override;

    /**
     * Registers a SumoMobility module for updates of the specified SUMO vehicle.
     *
     * @param vehicleId Non-empty SUMO vehicle identifier.
     * @param mobility Mobility module instance to bind.
     */
    void bindMobility(const std::string& vehicleId, SumoMobility& mobility);

    /**
     * Unregisters a previously bound SumoMobility module.
     *
     * @param vehicleId SUMO vehicle identifier.
     * @param mobility Mobility module instance to unbind.
     */
    void unbindMobility(const std::string& vehicleId, const SumoMobility& mobility);

    /**
     * Registers a SumoPedestrianMobility module for updates of the specified SUMO person.
     *
     * @param personId Non-empty SUMO person identifier.
     * @param mobility Pedestrian mobility module instance to bind.
     */
    void bindPedestrianMobility(const std::string& personId, SumoPedestrianMobility& mobility);

    /**
     * Unregisters a previously bound SumoPedestrianMobility module.
     *
     * @param personId SUMO person identifier.
     * @param mobility Pedestrian mobility module instance to unbind.
     */
    void unbindPedestrianMobility(const std::string& personId, const SumoPedestrianMobility& mobility);

    /**
     * Enables querying SUMO vehicle type IDs before the first simulation step.
     */
    void requestVehicleTypes();

    /**
     * Looks up the current active vehicle state for a bound mobility module.
     *
     * @param mobility Bound vehicle mobility module.
     * @return Pointer to the active vehicle state, or `nullptr` if not live.
     */
    const SumoVehicleState *findBoundVehicle(const SumoMobility& mobility) const;

    /**
     * Enqueues a speed override or speed release request for a bound vehicle at the next step boundary.
     *
     * @param mobility Bound vehicle mobility module.
     * @param speed Finite nonnegative target speed in m/s, or `std::nullopt` to release control.
     */
    void requestSpeed(const SumoMobility& mobility, std::optional<double> speed);

    /**
     * Enqueues a reroute request for a bound vehicle starting from its current road edge.
     *
     * @param mobility Bound vehicle mobility module.
     * @param edges Non-empty sequence of ordinary SUMO edge IDs beginning with the vehicle's current edge.
     */
    void requestRoute(const SumoMobility& mobility, const std::vector<std::string>& edges);

    /**
     * Enqueues a conditional traffic light phase change to execute at the next step boundary.
     *
     * @param id SUMO traffic light controller identifier.
     * @param expectedProgram Active program ID required when the command is submitted.
     * @param expectedPhase Current phase index required when the command is submitted.
     * @param phaseIndex Target phase index to switch to (distinct from `expectedPhase`).
     */
    void requestTrafficLightPhase(const std::string& id, const std::string& expectedProgram, int expectedPhase, int phaseIndex);

    /**
     * Checks whether a SumoMobility module is currently bound to the given vehicle ID.
     *
     * @param vehicleId SUMO vehicle identifier.
     * @return True if a SumoMobility module is bound to `vehicleId`, false otherwise.
     */
    bool isVehicleBound(const std::string& vehicleId) const { return mobilityBindings.count(vehicleId) != 0; }

    /**
     * Checks whether pedestrian observation is enabled via the `observePedestrians` parameter.
     *
     * @return True if pedestrian observation is enabled, false otherwise.
     */
    bool isPedestrianObservationEnabled() const { return par("observePedestrians").boolValue(); }

    /**
     * Checks whether a SumoPedestrianMobility module is currently bound to the given person ID.
     *
     * @param personId SUMO person identifier.
     * @return True if a SumoPedestrianMobility module is bound to `personId`, false otherwise.
     */
    bool isPedestrianBound(const std::string& personId) const { return pedestrianMobilityBindings.count(personId) != 0; }

    /**
     * Checks whether the given traffic light ID is configured in `trafficLightIds`.
     *
     * @param trafficLightId SUMO traffic light controller identifier.
     * @return True if `trafficLightId` is in `trafficLightIds`, false otherwise.
     */
    bool isTrafficLightRequested(const std::string& trafficLightId) const;

    /**
     * Gets the most recently committed SUMO simulation step snapshot.
     *
     * @return Const reference to the latest committed Snapshot.
     */
    const Snapshot& getSnapshot() const { return snapshot; }
};

} // namespace inet

#endif
