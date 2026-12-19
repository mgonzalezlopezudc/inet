//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOPHYSICALENVIRONMENT_H
#define __INET_SUMOPHYSICALENVIRONMENT_H

#include <map>
#include <memory>

#include "inet/common/ModuleRefByPar.h"
#include "inet/common/geometry/shape/Cuboid.h"
#include "inet/environment/common/PhysicalEnvironment.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {
namespace physicalenvironment {

/**
 * PhysicalEnvironment extension that exposes live SUMO vehicles as dynamic obstacle objects.
 *
 * Combines static environment obstacles with per-vehicle body and cabin cuboids
 * positioned from the current SumoScenarioManager snapshot for radio line-of-sight
 * and attenuation queries.
 */
class INET_API SumoPhysicalEnvironment : public PhysicalEnvironment
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    Cuboid body{Coord(4.5, 1.82, 0.90)}; ///< Shared cuboid shape representing each vehicle's lower body.
    Cuboid cabin{Coord(2.85, 1.55, 0.62)}; ///< Shared cuboid shape representing each vehicle's upper cabin.
    /// Dimensions in vehicle coordinates and longitudinal offsets from its front bumper.
    struct VehicleGeometry
    {
        Cuboid body;
        Cuboid cabin;
        double bodyOffset;
        double cabinOffset;
        VehicleGeometry(const Coord& bodySize, const Coord& cabinSize, double bodyOffset, double cabinOffset) :
            body(bodySize), cabin(cabinSize), bodyOffset(bodyOffset), cabinOffset(cabinOffset) {}
    };
    std::map<std::string, std::unique_ptr<VehicleGeometry>> geometries; ///< Optional shapes by SUMO type ID.
    mutable simtime_t vehicleTime = -1; ///< Snapshot timestamp for which `vehicleObjects` was last rebuilt.
    mutable std::vector<std::unique_ptr<PhysicalObject>> vehicleObjects; ///< Cached dynamic obstacle objects for active vehicles.

    /**
     * Initializes the base physical environment and binds to SumoScenarioManager without a static object cache.
     *
     * @param stage Initialization stage index.
     */
    virtual void initialize(int stage) override;

    /**
     * Rebuilds `vehicleObjects` from the current SumoScenarioManager snapshot when the snapshot time advances.
     */
    void updateVehicles() const;

  public:
    /**
     * Queries the total number of static and dynamic SUMO vehicle physical objects.
     *
     * @return Combined count of static and dynamic physical objects.
     */
    virtual int getNumObjects() const override;

    /**
     * Queries the physical object at the specified index across static and dynamic vehicle objects.
     *
     * @param index Zero-based object index.
     * @return Pointer to the PhysicalObject at the given index.
     */
    virtual const PhysicalObject *getObject(int index) const override;

    /**
     * Visits all static objects and current SUMO vehicle objects potentially intersecting a line segment.
     *
     * @param visitor Visitor callback invoked for each candidate PhysicalObject.
     * @param lineSegment Query line segment in environment coordinates.
     */
    virtual void visitObjects(const IVisitor *visitor, const LineSegment& lineSegment) const override;
};

} // namespace physicalenvironment
} // namespace inet

#endif
