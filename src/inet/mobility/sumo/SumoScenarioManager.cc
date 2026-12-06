//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/mobility/sumo/SumoScenarioManager.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/mobility/sumo/SumoPedestrianMobility.h"
#include "inet/mobility/sumo/SumoTraCISession.h"

namespace inet {

Define_Module(SumoScenarioManager);

const simsignal_t SumoScenarioManager::stepCompletedSignal = registerSignal("stepCompleted");

static int64_t toMilliseconds(double seconds, const char *description)
{
    double milliseconds = std::round(seconds * 1000);
    if (std::isfinite(milliseconds) && milliseconds >= -0x1p63 && milliseconds < 0x1p63) {
        double roundTrip = milliseconds / 1000;
        double infinity = std::numeric_limits<double>::infinity();
        if (seconds >= std::nextafter(roundTrip, -infinity) && seconds <= std::nextafter(roundTrip, infinity))
            return static_cast<int64_t>(milliseconds);
    }
    throw cRuntimeError("Invalid SUMO %s %.17g s: expected whole milliseconds", description, seconds);
}

static std::optional<simtime_t> toSwitchTime(double seconds)
{
    if (!std::isfinite(seconds) || seconds < 0 || seconds > SimTime::getMaxTime().dbl())
        return std::nullopt;
    try {
        return SimTime(toMilliseconds(seconds, "next switch time"), SIMTIME_MS);
    }
    catch (const cRuntimeError&) {
        return std::nullopt;
    }
}

static std::vector<std::string> readIds(const cPar& parameter)
{
    auto ids = cStringTokenizer(parameter.stringValue()).asVector();
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
    return ids;
}

SumoScenarioManager::~SumoScenarioManager()
{
    if (stepTimer != nullptr)
        cancelAndDelete(stepTimer);
}

std::unique_ptr<SumoSession> SumoScenarioManager::createSession() const
{
    auto backend = par("backend").stdstringValue();
    if (backend == "traci")
        return std::make_unique<SumoTraCISession>();
    if (backend != "embedded")
        throw cRuntimeError("Unknown SUMO backend '%s'", backend.c_str());
    // The embedded adapter registers itself when the optional feature is built.
    auto factory = cObjectFactory::find("inet::SumoEmbeddedSession");
    if (factory == nullptr)
        throw cRuntimeError("The embedded SUMO backend requires the SumoEmbedded project feature");
    std::unique_ptr<cObject> object(factory->createOne());
    auto adapter = check_and_cast<SumoSession *>(object.get());
    object.release();
    return std::unique_ptr<SumoSession>(adapter);
}

void SumoScenarioManager::initialize()
{
    SimpleModule::initialize();
    trafficLightIds = readIds(par("trafficLightIds"));
    laneAreaDetectorIds = readIds(par("laneAreaDetectorIds"));
    observeVehicleLanes = par("observeVehicleLanes");
    observeTrafficLightTiming = par("observeTrafficLightTiming");
    SumoSession::Options options{par("sumoExecutable").stdstringValue(), par("sumoConfiguration").stdstringValue(),
        int(par("sumoSeed")), int(par("traciPort"))};
    session = createSession();
    try {
        auto clock = session->open(options);
        if (toMilliseconds(clock.time, "start time") != 0)
            throw cRuntimeError("SUMO must start at zero, returned %.17g s", clock.time);
        auto milliseconds = toMilliseconds(clock.stepLength, "step length");
        if (milliseconds <= 0)
            throw cRuntimeError("SUMO step length must be positive, returned %.17g s", clock.stepLength);
        if (SimTime::getScaleExp() <= SIMTIME_MS &&
            milliseconds > SimTime::getMaxTime().inUnit(SIMTIME_MS))
            throw cRuntimeError("Cannot represent the SUMO step length %lld ms at the configured simulation time resolution",
                static_cast<long long>(milliseconds));
        stepLength = SimTime(milliseconds, SIMTIME_MS);
        stepTimer = new cMessage("stepTimer");
        stepTimer->setSchedulingPriority(-1);
        scheduleAt(stepLength, stepTimer);
    }
    catch (const std::exception& error) {
        session.reset();
        throw cRuntimeError("SUMO initialization at t=0 failed: %s", error.what());
    }
}

void SumoScenarioManager::handleMessage(cMessage *message)
{
    if (message != stepTimer)
        throw cRuntimeError("Unexpected message '%s'", message->getName());
    try {
        auto next = validateObservation(session->advance(observeVehicleLanes), simTime());
        readOptionalObservations(next);
        commitSnapshot(std::move(next));
        emit(stepCompletedSignal, snapshot.time);
        submitTrafficRequests();
        if (stepLength <= SimTime::getMaxTime() - simTime())
            scheduleAt(simTime() + stepLength, stepTimer);
    }
    catch (const std::exception& error) {
        session.reset();
        throw cRuntimeError("SUMO step at t=%s failed: %s", simTime().str().c_str(), error.what());
    }
}

SumoScenarioManager::Snapshot SumoScenarioManager::validateObservation(SumoObservation&& observation, simtime_t expectedTime) const
{
    if (toMilliseconds(observation.time, "step time") != expectedTime.inUnit(SIMTIME_MS))
        throw cRuntimeError("SUMO clock mismatch: expected %s s, returned %.17g s", expectedTime.str().c_str(), observation.time);
    if (!observation.teleporting.empty())
        throw cRuntimeError("SUMO vehicle '%s' started teleporting", observation.teleporting.front().c_str());
    std::sort(observation.departed.begin(), observation.departed.end());
    std::sort(observation.arrived.begin(), observation.arrived.end());
    for (const auto& [id, state] : observation.vehicles) {
        if (!std::isfinite(state.position.x) || !std::isfinite(state.position.y) || state.position.z != 0 ||
            !std::isfinite(state.heading) || state.heading < 0 || state.heading >= 360 ||
            !std::isfinite(state.speed) || state.speed < 0 || !std::isfinite(state.acceleration))
            throw cRuntimeError("Invalid SUMO sample for vehicle '%s'", id.c_str());
    }
    for (const auto& [id, state] : snapshot.vehicles) {
        if (observation.vehicles.count(id) == 0 &&
            !std::binary_search(observation.arrived.begin(), observation.arrived.end(), id))
            throw cRuntimeError("SUMO vehicle '%s' disappeared without arriving", id.c_str());
    }
    return {expectedTime, std::move(observation.vehicles), std::move(observation.departed), std::move(observation.arrived), {}, {}, {}, {}};
}

void SumoScenarioManager::readOptionalObservations(Snapshot& next)
{
    if (isPedestrianObservationEnabled()) {
        next.pedestrians = session->readPedestrianObservation();
        auto& pedestrians = next.pedestrians;
        std::sort(pedestrians.departed.begin(), pedestrians.departed.end());
        std::sort(pedestrians.arrived.begin(), pedestrians.arrived.end());
        for (const auto& [id, state] : pedestrians.samples) {
            if (!std::isfinite(state.position.x) || !std::isfinite(state.position.y) || state.position.z != 0 ||
                !std::isfinite(state.heading) || state.heading < 0 || state.heading >= 360 ||
                !std::isfinite(state.speed) || state.speed < 0)
                throw cRuntimeError("Invalid SUMO sample for person '%s'", id.c_str());
        }
    }
    if (observeVehicleTypes) {
        for (auto& [id, state] : next.vehicles) {
            auto previous = snapshot.vehicles.find(id);
            if (previous != snapshot.vehicles.end() && !std::binary_search(next.departed.begin(), next.departed.end(), id))
                state.typeId = previous->second.typeId;
            else {
                try {
                    state.typeId = session->getVehicleTypeId(id);
                    if (state.typeId.empty())
                        throw cRuntimeError("empty type ID");
                }
                catch (const std::exception& error) {
                    throw cRuntimeError("Cannot read type for SUMO vehicle '%s': %s", id.c_str(), error.what());
                }
            }
        }
    }
    for (const auto& id : trafficLightIds) {
        try {
            next.trafficLights.emplace(id, session->getTrafficLightState(id));
            if (observeTrafficLightTiming) {
                auto timing = session->getTrafficLightTiming(id);
                next.trafficLightTiming.emplace(id, TrafficLightTiming{std::move(timing.programId), timing.phaseIndex, toSwitchTime(timing.nextSwitch)});
            }
        }
        catch (const std::exception& error) {
            throw cRuntimeError("Cannot read SUMO traffic light '%s': %s", id.c_str(), error.what());
        }
    }
    for (const auto& id : laneAreaDetectorIds) {
        try {
            next.laneAreaCounts.emplace(id, session->getLaneAreaCounts(id));
        }
        catch (const std::exception& error) {
            throw cRuntimeError("Cannot read SUMO lane-area detector '%s': %s", id.c_str(), error.what());
        }
    }
}

static void checkMobilityBounds(const char *kind, const std::string& id, const Coord& position, double speed, const IMobility& mobility)
{
    if (speed > mobility.getMaxSpeed())
        throw cRuntimeError("SUMO %s '%s' speed %g m/s exceeds its mobility bound of %g m/s",
            kind, id.c_str(), speed, mobility.getMaxSpeed());
    const auto& minimum = mobility.getConstraintAreaMin();
    const auto& maximum = mobility.getConstraintAreaMax();
    if (!position.isInBoundary(minimum, maximum))
        throw cRuntimeError("SUMO %s '%s' position (%g, %g, %g) m is outside its mobility bounds "
            "(%g, %g, %g) to (%g, %g, %g) m", kind, id.c_str(), position.x, position.y, position.z,
            minimum.x, minimum.y, minimum.z, maximum.x, maximum.y, maximum.z);
}

void SumoScenarioManager::commitSnapshot(Snapshot&& next)
{
    for (const auto& [id, mobility] : mobilityBindings) {
        auto vehicle = next.vehicles.find(id);
        if (vehicle != next.vehicles.end())
            checkMobilityBounds("vehicle", id, vehicle->second.position, vehicle->second.speed, *mobility);
    }
    for (const auto& [id, mobility] : pedestrianMobilityBindings) {
        auto pedestrian = next.pedestrians.samples.find(id);
        if (pedestrian != next.pedestrians.samples.end())
            checkMobilityBounds("person", id, pedestrian->second.position, pedestrian->second.speed, *mobility);
    }
    snapshot = std::move(next);
    std::vector<SumoMobility *> changed;
    for (const auto& [id, mobility] : mobilityBindings) {
        auto vehicle = snapshot.vehicles.find(id);
        if (mobility->updateFromSnapshot(vehicle == snapshot.vehicles.end() ? nullptr : &vehicle->second))
            changed.push_back(mobility);
    }
    std::vector<SumoPedestrianMobility *> changedPedestrians;
    for (const auto& [id, mobility] : pedestrianMobilityBindings) {
        auto pedestrian = snapshot.pedestrians.samples.find(id);
        if (mobility->updateFromSnapshot(pedestrian == snapshot.pedestrians.samples.end() ? nullptr : &pedestrian->second))
            changedPedestrians.push_back(mobility);
    }
    for (auto mobility : changed)
        mobility->emitMobilityStateChangedSignal();
    for (auto mobility : changedPedestrians)
        mobility->emitMobilityStateChangedSignal();

    EV_DETAIL << "SUMO step " << snapshot.time << endl;
    for (const auto& id : snapshot.departed)
        EV_DETAIL << "SUMO departed " << id << endl;
    for (const auto& id : snapshot.arrived)
        EV_DETAIL << "SUMO arrived " << id << endl;
    for (const auto& id : snapshot.pedestrians.departed)
        EV_DETAIL << "SUMO person departed " << id << endl;
    for (const auto& id : snapshot.pedestrians.arrived)
        EV_DETAIL << "SUMO person arrived " << id << endl;
    for (const auto& [id, state] : snapshot.pedestrians.samples)
        EV_DETAIL << "SUMO person sample " << id << " " << state.edgeId << " "
                  << opp_stringf("%.17g %.17g %.17g %.17g", state.position.x, state.position.y, state.heading, state.speed) << endl;
    for (const auto& [id, state] : snapshot.trafficLights)
        EV_DETAIL << "SUMO signal " << id << " " << state << endl;
    for (const auto& [id, timing] : snapshot.trafficLightTiming)
        EV_DETAIL << "SUMO timing " << id << " " << timing.programId << " " << timing.phaseIndex << " "
                  << (timing.nextSwitch ? timing.nextSwitch->str() : "-") << endl;
    for (const auto& [id, counts] : snapshot.laneAreaCounts)
        EV_DETAIL << "SUMO detector " << id << " " << counts.vehicles << " " << counts.halting << endl;
    for (const auto& [id, state] : snapshot.vehicles) {
        EV_DETAIL << "SUMO sample " << id << " " << state.position.x << " " << state.position.y << " "
                  << state.heading << " " << state.speed << " " << state.acceleration << endl;
        if (state.approach) {
            const auto& approach = *state.approach;
            EV_DETAIL << "SUMO lane " << id << " " << approach.edgeId << " " << approach.laneId << " "
                      << approach.lanePosition.value_or(-1) << endl;
            if (approach.signal) {
                const auto& signal = *approach.signal;
                EV_DETAIL << "SUMO approach " << id << " " << signal.id << " " << signal.linkIndex << " "
                          << signal.distance << " " << signal.state << endl;
            }
        }
        auto binding = mobilityBindings.find(id);
        if (binding != mobilityBindings.end()) {
            auto mobility = binding->second;
            const auto& position = mobility->getCurrentPosition();
            EV_DETAIL << "SUMO pose " << id << " " << position.x << " " << position.y << " " << position.z
                      << " " << mobility->getCurrentAngularPosition().toEulerAngles().alpha.get<deg>() << endl;
        }
    }
}

void SumoScenarioManager::bindMobility(const std::string& vehicleId, SumoMobility& mobility)
{
    if (vehicleId.empty())
        throw cRuntimeError("SUMO mobility vehicleId must not be empty");
    auto sample = snapshot.vehicles.find(vehicleId);
    if (sample != snapshot.vehicles.end())
        checkMobilityBounds("vehicle", vehicleId, sample->second.position, sample->second.speed, mobility);
    if (!mobilityBindings.emplace(vehicleId, &mobility).second)
        throw cRuntimeError("Duplicate SUMO mobility binding for vehicle '%s'", vehicleId.c_str());
}

void SumoScenarioManager::unbindMobility(const std::string& vehicleId, const SumoMobility& mobility)
{
    auto binding = mobilityBindings.find(vehicleId);
    if (binding != mobilityBindings.end() && binding->second == &mobility)
        mobilityBindings.erase(binding);
}

void SumoScenarioManager::bindPedestrianMobility(const std::string& personId, SumoPedestrianMobility& mobility)
{
    if (!isPedestrianObservationEnabled())
        throw cRuntimeError("SUMO pedestrian mobility requires observePedestrians");
    if (personId.empty())
        throw cRuntimeError("SUMO pedestrian mobility personId must not be empty");
    auto sample = snapshot.pedestrians.samples.find(personId);
    if (sample != snapshot.pedestrians.samples.end())
        checkMobilityBounds("person", personId, sample->second.position, sample->second.speed, mobility);
    if (!pedestrianMobilityBindings.emplace(personId, &mobility).second)
        throw cRuntimeError("Duplicate SUMO mobility binding for person '%s'", personId.c_str());
}

void SumoScenarioManager::unbindPedestrianMobility(const std::string& personId, const SumoPedestrianMobility& mobility)
{
    auto binding = pedestrianMobilityBindings.find(personId);
    if (binding != pedestrianMobilityBindings.end() && binding->second == &mobility)
        pedestrianMobilityBindings.erase(binding);
}

bool SumoScenarioManager::isTrafficLightRequested(const std::string& trafficLightId) const
{
    return std::binary_search(trafficLightIds.begin(), trafficLightIds.end(), trafficLightId);
}

void SumoScenarioManager::requestVehicleTypes()
{
    Enter_Method_Silent();
    if (snapshot.time != SIMTIME_ZERO)
        throw cRuntimeError("SUMO vehicle type sampling must be requested before the first step");
    observeVehicleTypes = true;
}

const SumoVehicleState *SumoScenarioManager::findActiveVehicle(const std::string& id) const
{
    auto sample = snapshot.vehicles.find(id);
    if (sample == snapshot.vehicles.end() || std::binary_search(snapshot.arrived.begin(), snapshot.arrived.end(), id))
        return nullptr;
    return &sample->second;
}

const SumoVehicleState *SumoScenarioManager::findBoundVehicle(const SumoMobility& mobility) const
{
    auto binding = mobilityBindings.find(mobility.vehicleId);
    if (binding == mobilityBindings.end() || binding->second != &mobility)
        return nullptr;
    return findActiveVehicle(mobility.vehicleId);
}

void SumoScenarioManager::requestSpeed(const SumoMobility& mobility, std::optional<double> speed)
{
    Enter_Method_Silent();
    const auto& id = mobility.vehicleId;
    if (speed && (!std::isfinite(*speed) || *speed < 0))
        throw cRuntimeError("SUMO target speed for '%s' must be finite and nonnegative", id.c_str());
    if (!findBoundVehicle(mobility))
        throw cRuntimeError("SUMO vehicle '%s' needs a live sample before requesting speed control", id.c_str());
    trafficRequests.push_back({simTime(), SpeedRequest{id, speed}});
}

void SumoScenarioManager::requestRoute(const SumoMobility& mobility, const std::vector<std::string>& edges)
{
    Enter_Method_Silent();
    const auto& id = mobility.vehicleId;
    const auto *vehicle = findBoundVehicle(mobility);
    if (!vehicle || !vehicle->approach || vehicle->approach->edgeId.empty())
        throw cRuntimeError("SUMO vehicle '%s' needs a live road edge before requesting a route", id.c_str());
    if (edges.empty() || std::any_of(edges.begin(), edges.end(), [](const auto& edge) { return edge.empty() || edge.front() == ':'; }))
        throw cRuntimeError("SUMO route for '%s' must contain ordinary edge IDs", id.c_str());
    if (edges.front() != vehicle->approach->edgeId)
        throw cRuntimeError("SUMO route for '%s' must start on its current edge '%s'", id.c_str(), vehicle->approach->edgeId.c_str());
    trafficRequests.push_back({simTime(), RouteRequest{id, edges}});
    EV_DETAIL << "SUMO requested route " << id << " " << edges.front() << endl;
}

void SumoScenarioManager::requestTrafficLightPhase(const std::string& id, const std::string& expectedProgram, int expectedPhase, int phaseIndex)
{
    Enter_Method_Silent();
    if (snapshot.trafficLightTiming.count(id) == 0)
        throw cRuntimeError("SUMO traffic light '%s' needs a live timing sample before requesting a phase", id.c_str());
    if (expectedProgram.empty() || expectedPhase < 0 || phaseIndex < 0 || expectedPhase == phaseIndex)
        throw cRuntimeError("SUMO phase request for '%s' needs a program ID and two distinct nonnegative phases", id.c_str());
    trafficRequests.push_back({simTime(), PhaseRequest{id, expectedProgram, expectedPhase, phaseIndex}});
    EV_DETAIL << "SUMO requested phase " << id << " " << phaseIndex << endl;
}

void SumoScenarioManager::submitTrafficRequests()
{
    std::set<std::string> changedLights;
    while (!trafficRequests.empty() && trafficRequests.front().requestedAt < snapshot.time) {
        auto request = std::move(trafficRequests.front());
        trafficRequests.pop_front();
        if (auto speed = std::get_if<SpeedRequest>(&request.command))
            submit(*speed);
        else if (auto route = std::get_if<RouteRequest>(&request.command))
            submit(*route);
        else
            submit(std::get<PhaseRequest>(request.command), changedLights);
    }
}

void SumoScenarioManager::submit(const SpeedRequest& request)
{
    const auto& id = request.vehicleId;
    if (!findActiveVehicle(id)) {
        EV_DETAIL << "SUMO discarded speed request for " << id << endl;
        return;
    }
    try {
        session->setSpeed(id, request.speed);
    }
    catch (const std::exception& error) {
        throw cRuntimeError("Cannot submit SUMO speed request for '%s': %s", id.c_str(), error.what());
    }
    if (request.speed)
        EV_DETAIL << "SUMO set speed " << id << " " << *request.speed << endl;
    else
        EV_DETAIL << "SUMO released speed " << id << endl;
}

void SumoScenarioManager::submit(const RouteRequest& request)
{
    const auto& id = request.vehicleId;
    const auto *vehicle = findActiveVehicle(id);
    if (!vehicle || !vehicle->approach || vehicle->approach->edgeId != request.edges.front()) {
        EV_DETAIL << "SUMO discarded route request for " << id << " because the vehicle is no longer on " << request.edges.front() << endl;
        return;
    }
    try {
        session->setRoute(id, request.edges);
    }
    catch (const std::exception& error) {
        throw cRuntimeError("Cannot submit SUMO route request for '%s': %s", id.c_str(), error.what());
    }
    EV_DETAIL << "SUMO set route " << id << " " << opp_join(request.edges, " ") << endl;
}

void SumoScenarioManager::submit(const PhaseRequest& request, std::set<std::string>& changedLights)
{
    const auto& id = request.lightId;
    auto timing = snapshot.trafficLightTiming.find(id);
    if (timing == snapshot.trafficLightTiming.end() || timing->second.programId != request.expectedProgram || timing->second.phaseIndex != request.expectedPhase) {
        EV_DETAIL << "SUMO discarded stale phase request for " << id << endl;
        return;
    }
    if (!changedLights.insert(id).second) {
        EV_DETAIL << "SUMO discarded additional phase request for " << id << endl;
        return;
    }
    try {
        session->setTrafficLightPhase(id, request.phaseIndex);
    }
    catch (const std::exception& error) {
        throw cRuntimeError("Cannot submit SUMO phase request for '%s': %s", id.c_str(), error.what());
    }
    EV_DETAIL << "SUMO set phase " << id << " " << request.phaseIndex << endl;
}

void SumoScenarioManager::finish()
{
    if (session != nullptr)
        session->close();
    session.reset();
    SimpleModule::finish();
}

} // namespace inet
