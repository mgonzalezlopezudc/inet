//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOMOBILITY_H
#define __INET_SUMOMOBILITY_H

#include <map>

#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/base/MobilityBase.h"
#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

class SumoScenarioManager;

/**
 * Mobility module driven by a vehicle in a SUMO simulation via SumoScenarioManager.
 *
 * Updates position, orientation, velocity, and acceleration discretely at each
 * SUMO step boundary and allows applications to request speed overrides or
 * route changes for the bound vehicle.
 */
class INET_API SumoMobility : public MobilityBase
{
    friend class SumoScenarioManager;

  protected:
    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    std::string vehicleId; ///< Bound SUMO vehicle identifier.
    Coord velocity = Coord::ZERO; ///< Current 3D velocity vector in m/s.
    Coord acceleration = Coord::ZERO; ///< Current 3D acceleration vector in m/s².
    double maxSpeed = 0; ///< Configured upper speed bound in m/s.
    std::map<int, double> speedLimits; ///< Concurrent targets keyed by module ID, or -1 for the original API.
    void setSpeedTarget(int ownerId, std::optional<double> speed);
    std::optional<double> effectiveSpeed() const;

    /**
     * Initializes mobility parameters and binds this module to SumoScenarioManager.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Sets the initial vehicle pose from the current SUMO snapshot if already present.
     */
    virtual void initializePosition() override;

    /**
     * Rejects unexpected self-messages because updates are driven externally by SumoScenarioManager.
     *
     * @param message Unexpected self-message.
     */
    virtual void handleSelfMessage(cMessage *message) override;

    /**
     * Applies a SUMO vehicle state sample to this mobility's pose, velocity, and acceleration.
     *
     * @param state Pointer to the vehicle's current state, or `nullptr` if absent in the snapshot.
     * @return True if any kinematic quantity changed.
     */
    bool updateFromSnapshot(const SumoVehicleState *state);

  public:
    /**
     * Unbinds this mobility module from SumoScenarioManager on destruction.
     */
    virtual ~SumoMobility() override;

    /**
     * Unbinds this mobility module from SumoScenarioManager if still bound.
     */
    void unbind();

    /**
     * Queues a speed override for this live vehicle at a traffic step boundary.
     *
     * @param speed Target vehicle speed in m/s.
     */
    void requestSpeed(double speed);

    /**
     * Returns speed control to SUMO at a traffic step boundary.
     */
    void releaseSpeedControl();

    /// Submit or replace one application's target. The lowest active speed wins.
    void requestSpeedLimit(cModule *owner, double speed);

    /// Withdraw this application's target, restoring any remaining target.
    void releaseSpeedLimit(cModule *owner);

    /**
     * Checks whether this bound vehicle has a live (non-arrived) sample in the current snapshot.
     *
     * @return True if the vehicle has a live sample, false otherwise.
     */
    bool hasLiveSample() const;

    /**
     * Queries the vehicle's current lane and upcoming-signal approach context, if available.
     *
     * @return Upcoming approach context if available, or `std::nullopt` otherwise.
     */
    std::optional<SumoVehicleApproach> getApproach() const;

    /**
     * Queues a reroute request for this vehicle starting at its current road edge.
     *
     * @param edges Ordered list of ordinary SUMO edge IDs starting with the current edge.
     */
    void requestRoute(const std::vector<std::string>& edges);

    /**
     * Gets the configured maximum speed bound in m/s.
     *
     * @return Configured maximum speed bound in m/s.
     */
    virtual double getMaxSpeed() const override { return maxSpeed; }

    /**
     * Reports whether vehicle position updates are continuous.
     *
     * @return False because SUMO updates vehicle position discretely at step boundaries.
     */
    virtual bool isPositionContinuous() const override { return false; }

    /**
     * Gets the current vehicle position in metres.
     *
     * @return Current vehicle position vector in metres.
     */
    virtual const Coord& getCurrentPosition() override { return lastPosition; }

    /**
     * Gets the current vehicle velocity in m/s.
     *
     * @return Current vehicle velocity vector in m/s.
     */
    virtual const Coord& getCurrentVelocity() override { return velocity; }

    /**
     * Gets the current vehicle acceleration in m/s².
     *
     * @return Current vehicle acceleration vector in m/s².
     */
    virtual const Coord& getCurrentAcceleration() override { return acceleration; }

    /**
     * Gets the current vehicle orientation quaternion.
     *
     * @return Current vehicle orientation quaternion.
     */
    virtual const Quaternion& getCurrentAngularPosition() override { return lastOrientation; }

    /**
     * Gets the current angular velocity.
     *
     * @return Identity quaternion (`Quaternion::IDENTITY`) representing zero angular velocity.
     */
    virtual const Quaternion& getCurrentAngularVelocity() override { return Quaternion::IDENTITY; }

    /**
     * Gets the current angular acceleration.
     *
     * @return Identity quaternion (`Quaternion::IDENTITY`) representing zero angular acceleration.
     */
    virtual const Quaternion& getCurrentAngularAcceleration() override { return Quaternion::IDENTITY; }
};

} // namespace inet

#endif
