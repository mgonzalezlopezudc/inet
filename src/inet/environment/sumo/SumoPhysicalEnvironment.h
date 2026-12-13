//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOPHYSICALENVIRONMENT_H
#define __INET_SUMOPHYSICALENVIRONMENT_H

#include <memory>

#include "inet/common/ModuleRefByPar.h"
#include "inet/common/geometry/shape/Cuboid.h"
#include "inet/environment/common/PhysicalEnvironment.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {
namespace physicalenvironment {

class INET_API SumoPhysicalEnvironment : public PhysicalEnvironment
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager;
    Cuboid body{Coord(4.5, 1.82, 0.90)};
    Cuboid cabin{Coord(2.85, 1.55, 0.62)};
    mutable simtime_t vehicleTime = -1;
    mutable std::vector<std::unique_ptr<PhysicalObject>> vehicleObjects;

    virtual void initialize(int stage) override;
    void updateVehicles() const;

  public:
    virtual int getNumObjects() const override;
    virtual const PhysicalObject *getObject(int index) const override;
    virtual void visitObjects(const IVisitor *visitor, const LineSegment& lineSegment) const override;
};

} // namespace physicalenvironment
} // namespace inet

#endif
