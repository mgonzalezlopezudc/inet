//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSPOSITION_H
#define __INET_ITSPOSITION_H

#include "inet/common/geometry/common/GeographicCoordinateSystem.h"
#include "inet/mobility/contract/IMobility.h"

namespace inet {

struct ItsPositionSample
{
    int64_t timestamp;
    Coord scenePosition;
    GeoCoord geographicPosition;
    double speed;
    double heading;
};

class INET_API ItsPosition : public SimpleModule
{
  private:
    IMobility *mobility = nullptr;
    IGeographicCoordinateSystem *coordinateSystem = nullptr;
    int64_t epochMilliseconds = 0;

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;

  public:
    int64_t getTimestamp() const;
    simtime_t toSimulationTime(int64_t timestamp) const;
    ItsPositionSample sample() const;
    Coord toScene(const GeoCoord& position) const;
};

} // namespace inet

#endif
