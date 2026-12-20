// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_FUSEDPOSITIONESTIMATE_H
#define __INET_FUSEDPOSITIONESTIMATE_H

#include "inet/common/geometry/common/Coord.h"

namespace inet {

/**
 * A position estimate in a surveyed Cartesian frame, with the root of the
 * position covariance trace in metres. Borrowed during synchronous signal delivery.
 */
class INET_API FusedPositionEstimate : public cObject
{
  private:
    std::string frameId;
    simtime_t timestamp;
    Coord position;
    double uncertainty = 0;

  public:
    FusedPositionEstimate() = default;
    FusedPositionEstimate(const std::string& frameId, simtime_t timestamp, const Coord& position, double uncertainty) :
        frameId(frameId), timestamp(timestamp), position(position), uncertainty(uncertainty) {}

    virtual FusedPositionEstimate *dup() const override { return new FusedPositionEstimate(*this); }
    const std::string& getFrameId() const { return frameId; }
    simtime_t getTimestamp() const { return timestamp; }
    const Coord& getPosition() const { return position; }
    double getUncertainty() const { return uncertainty; }
};

} // namespace inet

#endif
