//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSPOSITION_H
#define __INET_ITSPOSITION_H

#include "inet/common/geometry/common/GeographicCoordinateSystem.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet {

/**
 * Snapshot of a node's ITS kinematic and geographic state at a single instant.
 */
struct ItsPositionSample
{
    int64_t timestamp;           ///< TimestampIts in milliseconds since the configured ITS epoch.
    Coord scenePosition;         ///< Position in simulation scene coordinates (m).
    GeoCoord geographicPosition; ///< Position in WGS-84 geographic coordinates (deg, m).
    double speed;                ///< Horizontal ground speed in m/s.
    double heading;              ///< Heading clockwise from true north in degrees [0, 360).
};

/**
 * Bridges a node's INET mobility and coordinate system to ITS timestamps and geographic samples.
 */
class INET_API ItsPosition : public SimpleModule
{
  private:
    IMobility *mobility = nullptr; ///< Connected INET mobility module supplying scene position and velocity.
    IGeographicCoordinateSystem *coordinateSystem = nullptr; ///< Coordinate system converting between scene and WGS-84 coordinates.
    int64_t epochMilliseconds = 0; ///< ITS timestamp offset in milliseconds at simulation time zero.

  protected:
    /**
     * Returns the number of initialization stages required by ItsPosition.
     *
     * @return Total number of INET initialization stages.
     */
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }

    /**
     * Resolves the mobility, coordinate-system, and epoch-offset parameters.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;

  public:
    /**
     * Returns the current ITS timestamp (TimestampIts) in milliseconds.
     *
     * @return Current ITS timestamp in milliseconds since the configured ITS epoch.
     */
    int64_t getTimestamp() const;

    /**
     * Converts an ITS millisecond timestamp back into simulation time.
     *
     * @param timestamp ITS timestamp in milliseconds since the ITS epoch.
     * @return Corresponding simulation time.
     */
    simtime_t toSimulationTime(int64_t timestamp) const;

    /**
     * Samples the current position, geographic coordinates, speed, heading, and ITS timestamp.
     *
     * @return Populated ItsPositionSample for the current simulation time.
     */
    ItsPositionSample sample() const;

    /**
     * Converts a WGS-84 geographic coordinate into simulation scene coordinates.
     *
     * @param position Geographic coordinate to transform.
     * @return Scene coordinate in meters.
     */
    Coord toScene(const GeoCoord& position) const;
};

} // namespace inet

#endif
