//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>

#include "inet/applications/its/MapemService.h"
#include "inet/applications/its/SpatemService.h"
#include "inet/common/ModuleAccess.h"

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
