//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>

#include "inet/applications/its/MapemService.h"
#include "inet/applications/its/SpatemService.h"
#include "inet/common/ModuleAccess.h"

namespace inet {

class IntersectionObservationApp : public SimpleModule, public cListener
{
  private:
    static const simsignal_t movementPhaseSignal;
    static const simsignal_t movementTimingBoundSignal;
    static const simsignal_t movementObservationAgeSignal;

    opp_component_ptr<MapemService> mapem;
    opp_component_ptr<SpatemService> spatem;
    uint32_t sourceStationId = 0;
    uint8_t ingressLane = 0;
    uint8_t egressLane = 0;
    int64_t utcOriginMilliseconds = 0;
    simtime_t maxAge;
    std::optional<its::Mapem> topology;
    std::optional<its::Spatem> phases;
    cMessage *expiry = nullptr;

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
    }

    simtime_t creationTime(const its::Spatem& message) const
    {
        return SimTime(message.getPublicationTime() - utcOriginMilliseconds, SIMTIME_MS);
    }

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

    void publishObservation()
    {
        const auto movement = findMovement();
        const bool known = movement && movement->phase != its::MovementPhase::Unavailable;
        const auto endTime = known ? phases->getMinEndTime(*movement) : std::nullopt;
        emit(movementPhaseSignal, known ? static_cast<intval_t>(movement->phase) : -1);
        emit(movementTimingBoundSignal, endTime ? SimTime(*endTime - utcOriginMilliseconds, SIMTIME_MS) : SimTime(-1));
        emit(movementObservationAgeSignal, known ? simTime() - creationTime(*phases) : SimTime(-1));
    }

    void handleMessage(cMessage *message) override
    {
        ASSERT(message == expiry);
        publishObservation();
    }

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

  public:
    ~IntersectionObservationApp() override
    {
        if (mapem)
            mapem->unsubscribe(MapemService::mapemReceivedSignal, this);
        if (spatem)
            spatem->unsubscribe(SpatemService::spatemReceivedSignal, this);
        cancelAndDelete(expiry);
    }
};

Define_Module(IntersectionObservationApp);

const simsignal_t IntersectionObservationApp::movementPhaseSignal = registerSignal("movementPhase");
const simsignal_t IntersectionObservationApp::movementTimingBoundSignal = registerSignal("movementTimingBound");
const simsignal_t IntersectionObservationApp::movementObservationAgeSignal = registerSignal("movementObservationAge");

} // namespace inet
