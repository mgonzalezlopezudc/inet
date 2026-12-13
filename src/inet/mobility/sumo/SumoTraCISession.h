//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRACISESSION_H
#define __INET_SUMOTRACISESSION_H

#include <sys/types.h>

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

/**
 * Out-of-process SUMO session communicating over TraCI (`libtraci`).
 *
 * Spawns a managed SUMO child process on Linux, verifies socket ownership,
 * and drives the simulation with bounded startup and shutdown timeouts.
 */
class INET_API SumoTraCISession : public SumoSession
{
  protected:
    pid_t child = -1; ///< Process ID of the spawned SUMO child, or `-1` if none.
    int childDescriptor = -1; ///< Linux pidfd descriptor for monitoring the SUMO child process, or `-1`.
    bool connected = false; ///< True while the TraCI client connection is active.

    /**
     * Terminates (if still running) and reaps the spawned SUMO child process.
     */
    void reapChild() noexcept;

    /**
     * Releases any residual `libtraci` client connection state after a failure or close.
     */
    void releaseClient() noexcept;

    /**
     * Executes a TraCI client operation with `SIGPIPE` masked and cleans up on exception.
     *
     * @tparam Action Callable type implementing the TraCI operation.
     * @param operation Human-readable operation name used in error reporting.
     * @param action Callable to execute against `libtraci`.
     * @return Value returned by `action`.
     */
    template<typename Action> decltype(auto) call(const char *operation, Action action);

  public:
    /**
     * Default-constructs an unopened TraCI SUMO session.
     */
    SumoTraCISession() = default;

    /**
     * Copy construction is disallowed because a session owns a child process and TraCI connection.
     */
    SumoTraCISession(const SumoTraCISession&) = delete;

    /**
     * Copy assignment is disallowed because a session owns a child process and TraCI connection.
     */
    SumoTraCISession& operator=(const SumoTraCISession&) = delete;

    /**
     * Closes the TraCI session and terminates any remaining child process.
     */
    virtual ~SumoTraCISession() override;

    /**
     * Launches SUMO on the configured port, completes the TraCI handshake, and returns initial clock info.
     *
     * @param options Session startup parameters including executable, configuration, seed, and port.
     * @return Initial simulation clock metadata reported by SUMO.
     */
    virtual Clock open(const Options& options) override;

    /**
     * Advances the remote SUMO process by one step and returns the vehicle observation.
     *
     * @param observeVehicleLanes When true, collects lane and upcoming-signal approach details per vehicle.
     * @return Vehicle states and lifecycle transitions for the completed simulation step.
     */
    virtual SumoObservation advance(bool observeVehicleLanes = false) override;

    /**
     * Reads pedestrian states and lifecycle events via TraCI for the current step.
     *
     * @return Pedestrian states and lifecycle transitions for the current step.
     */
    virtual SumoPedestrianObservation readPedestrianObservation() override;

    /**
     * Queries the vehicle type identifier for the specified vehicle via TraCI.
     *
     * @param id SUMO vehicle identifier.
     * @return SUMO vehicle type identifier string.
     */
    virtual std::string getVehicleTypeId(const std::string& id) override;

    /**
     * Queries the red-yellow-green state string of a traffic light via TraCI.
     *
     * @param id SUMO traffic light controller identifier.
     * @return Traffic light signal state string.
     */
    virtual std::string getTrafficLightState(const std::string& id) override;

    /**
     * Queries the active program, phase index, and next switch time of a traffic light via TraCI.
     *
     * @param id SUMO traffic light controller identifier.
     * @return Active program, phase index, and next switch timing.
     */
    virtual SumoSignalTiming getTrafficLightTiming(const std::string& id) override;

    /**
     * Queries vehicle and halting counts for a lane-area detector via TraCI.
     *
     * @param id SUMO lane-area (E2) detector identifier.
     * @return Vehicle and halting counts reported by the detector.
     */
    virtual SumoLaneAreaCounts getLaneAreaCounts(const std::string& id) override;

    /**
     * Sets or clears a vehicle speed override via TraCI.
     *
     * @param id SUMO vehicle identifier.
     * @param speed Target speed in m/s, or `std::nullopt` to return control to SUMO.
     */
    virtual void setSpeed(const std::string& id, std::optional<double> speed) override;

    /**
     * Assigns a new edge route to a vehicle via TraCI.
     *
     * @param id SUMO vehicle identifier.
     * @param edges Ordered list of SUMO edge identifiers starting at the vehicle's current edge.
     */
    virtual void setRoute(const std::string& id, const std::vector<std::string>& edges) override;

    /**
     * Sets the active phase index of a traffic light controller via TraCI.
     *
     * @param id SUMO traffic light controller identifier.
     * @param phaseIndex Zero-based target phase index.
     */
    virtual void setTrafficLightPhase(const std::string& id, int phaseIndex) override;

    /**
     * Closes the TraCI connection, reaps the SUMO child process, and releases session ownership.
     */
    virtual void close() noexcept override;
};

} // namespace inet

#endif
