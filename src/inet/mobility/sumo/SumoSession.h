//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSESSION_H
#define __INET_SUMOSESSION_H

#include <atomic>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "inet/common/geometry/common/Coord.h"

namespace inet {

/**
 * State of the next traffic light along a vehicle's route.
 */
struct SumoUpcomingSignal
{
    std::string id; ///< Traffic light controller identifier in SUMO.
    int linkIndex; ///< Zero-based link index within the controller's signal state string.
    double distance; ///< Distance to the signal stop line in metres along the route.
    char state; ///< SUMO signal state character (e.g., `'r'`, `'y'`, `'g'`, `'G'`).
};

/**
 * Current road, lane, and upcoming traffic light context for a vehicle.
 */
struct SumoVehicleApproach
{
    std::string edgeId; ///< Current SUMO road edge identifier.
    std::string laneId; ///< Current SUMO lane identifier.
    std::optional<double> lanePosition; ///< Position along the lane in metres from the lane start, if available.
    std::optional<SumoUpcomingSignal> signal; ///< Next upcoming traffic light along the route, if any.
};

/**
 * Kinematic and approach state of a single SUMO vehicle at one simulation step.
 */
struct SumoVehicleState
{
    Coord position; ///< Front-bumper centre position in metres in INET coordinates.
    double heading; ///< SUMO navigation angle in degrees (clockwise from north).
    double speed; ///< Scalar vehicle speed in m/s.
    double acceleration; ///< Scalar longitudinal acceleration in m/s² along the heading.
    std::string typeId = {}; ///< SUMO vehicle type identifier when type observation is enabled.
    std::optional<SumoVehicleApproach> approach = std::nullopt; ///< Optional lane and upcoming-signal context.
};

/**
 * Active program and phase timing of a SUMO traffic light controller.
 */
struct SumoSignalTiming
{
    std::string programId; ///< Active traffic light program identifier.
    int phaseIndex; ///< Zero-based index of the current signal phase.
    double nextSwitch; ///< Absolute SUMO simulation time of the next phase switch in seconds.
};

/**
 * Kinematic state of a single SUMO pedestrian at one simulation step.
 */
struct SumoPedestrianState
{
    Coord position; ///< Pedestrian position in metres in INET coordinates.
    double heading; ///< SUMO navigation angle in degrees (clockwise from north).
    double speed; ///< Scalar walking speed in m/s.
    std::string edgeId; ///< Current SUMO road or walking edge identifier.
};

/**
 * Pedestrian samples and lifecycle transitions observed in a SUMO step.
 */
struct SumoPedestrianObservation
{
    std::map<std::string, SumoPedestrianState> samples; ///< Active pedestrian states keyed by SUMO person ID.
    std::vector<std::string> departed; ///< Identifiers of pedestrians that entered the network in this step.
    std::vector<std::string> arrived; ///< Identifiers of pedestrians that exited the network in this step.
};

/**
 * Vehicle counts reported by a SUMO lane-area (E2) detector.
 */
struct SumoLaneAreaCounts
{
    int vehicles; ///< Number of vehicles observed on the detector in the last step.
    int halting; ///< Number of halting vehicles on the detector in the last step.
};

/**
 * Full vehicle and simulation step snapshot returned by advancing a SUMO session.
 */
struct SumoObservation
{
    double time; ///< Current SUMO simulation time in seconds.
    std::map<std::string, SumoVehicleState> vehicles; ///< Active vehicle states keyed by SUMO vehicle ID.
    std::vector<std::string> departed; ///< Identifiers of vehicles that departed in this step.
    std::vector<std::string> arrived; ///< Identifiers of vehicles that arrived in this step.
    std::vector<std::string> teleporting; ///< Identifiers of vehicles that started teleporting in this step.
};

/**
 * Abstract interface to a single active SUMO simulation backend session.
 *
 * Implementations manage either an out-of-process TraCI connection or an
 * in-process embedded libsumo instance. At most one SumoSession may be active
 * per OMNeT++ process at any time.
 */
class INET_API SumoSession : public cObject
{
  private:
    static std::atomic<SumoSession *> activeSession; ///< Process-wide pointer to the currently active session.

  protected:
    /**
     * Claims process-wide ownership of the active SUMO session slot, throwing if another session is active.
     */
    void claimSession();

    /**
     * Releases process-wide ownership of the active SUMO session slot if held by this instance.
     */
    void releaseSession() noexcept;

    /**
     * Checks whether this instance currently owns the process-wide active SUMO session slot.
     *
     * @return True if this instance owns the active session slot, false otherwise.
     */
    bool ownsSession() const { return activeSession == this; }

  public:
    /**
     * Default-constructs an unopened SUMO session.
     */
    SumoSession() = default;

    /**
     * Copy construction is disallowed because a session owns unique backend state.
     */
    SumoSession(const SumoSession&) = delete;

    /**
     * Copy assignment is disallowed because a session owns unique backend state.
     */
    SumoSession& operator=(const SumoSession&) = delete;

    /**
     * Configuration parameters used to open a SUMO session.
     */
    struct Options {
        std::string executable; ///< Path or name of the SUMO executable (for out-of-process backends).
        std::string configuration; ///< Path to the SUMO `.sumocfg` scenario configuration file.
        int seed = 42; ///< Random seed passed to SUMO.
        int port = 0; ///< TCP port for TraCI communication, or `0` to select an ephemeral port.
    };

    /**
     * Initial simulation clock metadata returned by SUMO upon opening a session.
     */
    struct Clock {
        double time; ///< Initial SUMO simulation time in seconds.
        double stepLength; ///< Configured SUMO simulation step length in seconds.
    };

    /**
     * Destroys the SUMO session.
     */
    virtual ~SumoSession() = default;

    /**
     * Starts or connects to SUMO using the given options and returns its clock configuration.
     *
     * @param options Session startup parameters such as executable, configuration, seed, and port.
     * @return Initial simulation clock metadata reported by SUMO.
     */
    virtual Clock open(const Options& options) = 0;

    /**
     * Advances SUMO by one simulation step and returns the resulting vehicle observation.
     *
     * @param observeVehicleLanes When true, populates lane and upcoming-signal approach context per vehicle.
     * @return Vehicle states and lifecycle transitions for the completed simulation step.
     */
    virtual SumoObservation advance(bool observeVehicleLanes = false) = 0;

    /**
     * Reads pedestrian states and lifecycle events for the current simulation step.
     *
     * @return Pedestrian states and lifecycle transitions for the current step.
     */
    virtual SumoPedestrianObservation readPedestrianObservation();

    /**
     * Queries the SUMO vehicle type identifier for the given vehicle.
     *
     * @param id SUMO vehicle identifier.
     * @return SUMO vehicle type identifier string.
     */
    virtual std::string getVehicleTypeId(const std::string& id);

    /**
     * Queries the current red-yellow-green state string for a traffic light controller.
     *
     * @param id SUMO traffic light controller identifier.
     * @return Traffic light signal state string.
     */
    virtual std::string getTrafficLightState(const std::string& id) = 0;

    /**
     * Queries the active program, phase index, and next switch time of a traffic light controller.
     *
     * @param id SUMO traffic light controller identifier.
     * @return Active program, phase index, and next switch timing.
     */
    virtual SumoSignalTiming getTrafficLightTiming(const std::string& id);

    /**
     * Queries the vehicle and halting counts reported by a lane-area detector.
     *
     * @param id SUMO lane-area (E2) detector identifier.
     * @return Vehicle and halting counts reported by the detector.
     */
    virtual SumoLaneAreaCounts getLaneAreaCounts(const std::string& id);

    /**
     * Overrides a vehicle's speed or returns speed control to SUMO.
     *
     * @param id SUMO vehicle identifier.
     * @param speed Target speed in m/s, or `std::nullopt` to release manual speed control.
     */
    virtual void setSpeed(const std::string& id, std::optional<double> speed) = 0;

    /**
     * Assigns a new edge route to a live SUMO vehicle.
     *
     * @param id SUMO vehicle identifier.
     * @param edges Ordered list of SUMO edge identifiers starting at the vehicle's current edge.
     */
    virtual void setRoute(const std::string& id, const std::vector<std::string>& edges);

    /**
     * Switches a traffic light controller to the specified phase index.
     *
     * @param id SUMO traffic light controller identifier.
     * @param phaseIndex Zero-based target phase index in the controller's active program.
     */
    virtual void setTrafficLightPhase(const std::string& id, int phaseIndex);

    /**
     * Closes the SUMO session and releases all associated backend resources.
     */
    virtual void close() noexcept = 0;
};

} // namespace inet

#endif
