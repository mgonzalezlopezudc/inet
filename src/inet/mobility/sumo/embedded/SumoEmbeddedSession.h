//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOEMBEDDEDSESSION_H
#define __INET_SUMOEMBEDDEDSESSION_H

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

/**
 * In-process SUMO session backed directly by `libsumo`.
 */
class INET_API SumoEmbeddedSession : public SumoSession
{
  private:
    /**
     * Verifies that this session currently owns the active SUMO session slot.
     *
     * @param operation Human-readable operation name included in the exception if closed.
     */
    void checkOpen(const char *operation) const;

  public:
    /**
     * Closes the embedded SUMO simulation if it is still open.
     */
    virtual ~SumoEmbeddedSession() override;

    /**
     * Starts an in-process `libsumo` simulation with the given configuration and returns initial clock info.
     *
     * @param options Session startup parameters including configuration file path and seed.
     * @return Initial simulation clock metadata reported by SUMO.
     */
    virtual Clock open(const Options& options) override;

    /**
     * Advances the embedded SUMO simulation by one step and returns the vehicle observation.
     *
     * @param observeVehicleLanes When true, collects lane and upcoming-signal approach details per vehicle.
     * @return Vehicle states and lifecycle transitions for the completed simulation step.
     */
    virtual SumoObservation advance(bool observeVehicleLanes = false) override;

    /**
     * Reads pedestrian states and lifecycle events from `libsumo` for the current step.
     *
     * @return Pedestrian states and lifecycle transitions for the current step.
     */
    virtual SumoPedestrianObservation readPedestrianObservation() override;

    /**
     * Queries the SUMO vehicle type identifier for the specified vehicle.
     *
     * @param id SUMO vehicle identifier.
     * @return SUMO vehicle type identifier string.
     */
    virtual std::string getVehicleTypeId(const std::string& id) override;

    /**
     * Queries the current red-yellow-green state string of a traffic light controller.
     *
     * @param id SUMO traffic light controller identifier.
     * @return Traffic light signal state string.
     */
    virtual std::string getTrafficLightState(const std::string& id) override;

    /**
     * Queries the active program, phase index, and next switch time of a traffic light controller.
     *
     * @param id SUMO traffic light controller identifier.
     * @return Active program, phase index, and next switch timing.
     */
    virtual SumoSignalTiming getTrafficLightTiming(const std::string& id) override;

    /**
     * Queries vehicle and halting counts reported by a lane-area detector.
     *
     * @param id SUMO lane-area (E2) detector identifier.
     * @return Vehicle and halting counts reported by the detector.
     */
    virtual SumoLaneAreaCounts getLaneAreaCounts(const std::string& id) override;

    /**
     * Sets or clears a vehicle speed override in `libsumo`.
     *
     * @param id SUMO vehicle identifier.
     * @param speed Target speed in m/s, or `std::nullopt` to return control to SUMO.
     */
    virtual void setSpeed(const std::string& id, std::optional<double> speed) override;

    /**
     * Assigns a new edge route to a vehicle in `libsumo`.
     *
     * @param id SUMO vehicle identifier.
     * @param edges Ordered list of SUMO edge identifiers starting at the vehicle's current edge.
     */
    virtual void setRoute(const std::string& id, const std::vector<std::string>& edges) override;

    /**
     * Sets the active phase index of a traffic light controller in `libsumo`.
     *
     * @param id SUMO traffic light controller identifier.
     * @param phaseIndex Zero-based target phase index.
     */
    virtual void setTrafficLightPhase(const std::string& id, int phaseIndex) override;

    /**
     * Closes the embedded `libsumo` simulation and releases session ownership.
     */
    virtual void close() noexcept override;
};

} // namespace inet

#endif
