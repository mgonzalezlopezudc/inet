//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOPEDESTRIANMOBILITY_H
#define __INET_SUMOPEDESTRIANMOBILITY_H

#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/base/MobilityBase.h"

namespace inet {

class SumoScenarioManager;
struct SumoPedestrianState;

/**
 * Mobility module driven by a pedestrian in a SUMO simulation via SumoScenarioManager.
 *
 * Updates pedestrian position, orientation, and velocity discretely at each
 * SUMO step boundary.
 */
class INET_API SumoPedestrianMobility : public MobilityBase
{
    friend class SumoScenarioManager;

  protected:
    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    std::string personId; ///< Bound SUMO person identifier.
    Coord velocity = Coord::ZERO; ///< Current 3D velocity vector in m/s.
    double maxSpeed = 0; ///< Configured upper speed bound in m/s.

    /**
     * Initializes pedestrian mobility parameters and binds this module to SumoScenarioManager.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Sets the initial pedestrian pose from the current SUMO snapshot if already present.
     */
    virtual void initializePosition() override;

    /**
     * Rejects unexpected self-messages because updates are driven externally by SumoScenarioManager.
     *
     * @param message Unexpected self-message.
     */
    virtual void handleSelfMessage(cMessage *message) override;

    /**
     * Applies a SUMO pedestrian state sample to this mobility's pose and velocity.
     *
     * @param state Pointer to the pedestrian's current state, or `nullptr` if absent in the snapshot.
     * @return True if any kinematic quantity changed.
     */
    bool updateFromSnapshot(const SumoPedestrianState *state);

  public:
    /**
     * Unbinds this pedestrian mobility module from SumoScenarioManager on destruction.
     */
    virtual ~SumoPedestrianMobility() override;

    /**
     * Unbinds this pedestrian mobility module from SumoScenarioManager if still bound.
     */
    void unbind();

    /**
     * Gets the configured maximum speed bound in m/s.
     *
     * @return Configured maximum speed bound in m/s.
     */
    virtual double getMaxSpeed() const override { return maxSpeed; }

    /**
     * Reports whether pedestrian position updates are continuous.
     *
     * @return False because SUMO updates pedestrian position discretely at step boundaries.
     */
    virtual bool isPositionContinuous() const override { return false; }

    /**
     * Gets the current pedestrian position in metres.
     *
     * @return Current pedestrian position vector in metres.
     */
    virtual const Coord& getCurrentPosition() override { return lastPosition; }

    /**
     * Gets the current pedestrian velocity in m/s.
     *
     * @return Current pedestrian velocity vector in m/s.
     */
    virtual const Coord& getCurrentVelocity() override { return velocity; }

    /**
     * Gets the current pedestrian acceleration.
     *
     * @return Zero vector (`Coord::ZERO`) representing zero acceleration.
     */
    virtual const Coord& getCurrentAcceleration() override { return Coord::ZERO; }

    /**
     * Gets the current pedestrian orientation quaternion.
     *
     * @return Current pedestrian orientation quaternion.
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
