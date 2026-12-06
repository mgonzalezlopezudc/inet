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

class INET_API SumoScenarioManager : public SimpleModule
{
  public:
    static const simsignal_t stepCompletedSignal;

    struct TrafficLightTiming {
        std::string programId;
        int phaseIndex;
        std::optional<simtime_t> nextSwitch;
    };

    struct Snapshot {
        simtime_t time;
        std::map<std::string, SumoVehicleState> vehicles;
        std::vector<std::string> departed;
        std::vector<std::string> arrived;
        std::map<std::string, std::string> trafficLights;
        std::map<std::string, TrafficLightTiming> trafficLightTiming;
        std::map<std::string, SumoLaneAreaCounts> laneAreaCounts;
        SumoPedestrianObservation pedestrians;
    };

  protected:
    struct SpeedRequest {
        std::string vehicleId;
        std::optional<double> speed;
    };

    struct RouteRequest {
        std::string vehicleId;
        std::vector<std::string> edges;
    };

    struct PhaseRequest {
        std::string lightId;
        std::string expectedProgram;
        int expectedPhase;
        int phaseIndex;
    };

    struct TrafficRequest {
        simtime_t requestedAt;
        std::variant<SpeedRequest, RouteRequest, PhaseRequest> command;
    };

    std::unique_ptr<SumoSession> session;
    Snapshot snapshot;
    std::map<std::string, SumoMobility *> mobilityBindings;
    std::map<std::string, SumoPedestrianMobility *> pedestrianMobilityBindings;
    std::deque<TrafficRequest> trafficRequests;
    std::vector<std::string> trafficLightIds;
    std::vector<std::string> laneAreaDetectorIds;
    bool observeVehicleTypes = false;
    bool observeVehicleLanes = false;
    bool observeTrafficLightTiming = false;
    simtime_t stepLength;
    cMessage *stepTimer = nullptr;

    virtual std::unique_ptr<SumoSession> createSession() const;
    virtual void initialize() override;
    virtual void handleMessage(cMessage *message) override;
    virtual void finish() override;

    Snapshot validateObservation(SumoObservation&& observation, simtime_t expectedTime) const;
    void readOptionalObservations(Snapshot& next);
    void commitSnapshot(Snapshot&& next);
    const SumoVehicleState *findActiveVehicle(const std::string& id) const;
    void submitTrafficRequests();
    void submit(const SpeedRequest& request);
    void submit(const RouteRequest& request);
    void submit(const PhaseRequest& request, std::set<std::string>& changedLights);

  public:
    virtual ~SumoScenarioManager() override;
    void bindMobility(const std::string& vehicleId, SumoMobility& mobility);
    void unbindMobility(const std::string& vehicleId, const SumoMobility& mobility);
    void bindPedestrianMobility(const std::string& personId, SumoPedestrianMobility& mobility);
    void unbindPedestrianMobility(const std::string& personId, const SumoPedestrianMobility& mobility);
    void requestVehicleTypes();
    const SumoVehicleState *findBoundVehicle(const SumoMobility& mobility) const;
    void requestSpeed(const SumoMobility& mobility, std::optional<double> speed);
    void requestRoute(const SumoMobility& mobility, const std::vector<std::string>& edges);
    void requestTrafficLightPhase(const std::string& id, const std::string& expectedProgram, int expectedPhase, int phaseIndex);
    bool isVehicleBound(const std::string& vehicleId) const { return mobilityBindings.count(vehicleId) != 0; }
    bool isPedestrianObservationEnabled() const { return par("observePedestrians").boolValue(); }
    bool isPedestrianBound(const std::string& personId) const { return pedestrianMobilityBindings.count(personId) != 0; }
    bool isTrafficLightRequested(const std::string& trafficLightId) const;
    const Snapshot& getSnapshot() const { return snapshot; }
};

} // namespace inet

#endif
