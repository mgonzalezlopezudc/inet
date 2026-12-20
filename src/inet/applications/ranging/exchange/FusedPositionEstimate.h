// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_FUSEDPOSITIONESTIMATE_H
#define __INET_FUSEDPOSITIONESTIMATE_H

#include <map>
#include <string>
#include <utility>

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
    std::map<std::string, double> rangeInformationGains;

  public:
    FusedPositionEstimate() = default;
    FusedPositionEstimate(const std::string& frameId, simtime_t timestamp, const Coord& position, double uncertainty,
            std::map<std::string, double> rangeInformationGains = {}) :
        frameId(frameId), timestamp(timestamp), position(position), uncertainty(uncertainty),
        rangeInformationGains(std::move(rangeInformationGains)) {}

    virtual FusedPositionEstimate *dup() const override { return new FusedPositionEstimate(*this); }
    const std::string& getFrameId() const { return frameId; }
    simtime_t getTimestamp() const { return timestamp; }
    const Coord& getPosition() const { return position; }
    double getUncertainty() const { return uncertainty; }
    /** Predicted reduction of the position covariance trace in square metres by anchor identity. */
    const std::map<std::string, double>& getRangeInformationGains() const { return rangeInformationGains; }
};

} // namespace inet

#endif
