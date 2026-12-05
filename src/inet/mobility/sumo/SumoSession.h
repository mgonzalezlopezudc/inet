//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSESSION_H
#define __INET_SUMOSESSION_H

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "inet/common/geometry/common/Coord.h"

namespace inet {

struct SumoVehicleState
{
    Coord position;
    double heading; // SUMO navigation angle in degrees
    double speed; // m/s
    double acceleration; // m/s², along the heading
};

struct SumoObservation
{
    double time; // seconds
    std::map<std::string, SumoVehicleState> vehicles;
    std::vector<std::string> departed;
    std::vector<std::string> arrived;
    std::vector<std::string> teleporting;
};

class INET_API SumoSession
{
  public:
    struct Options {
        std::string executable;
        std::string configuration;
        int seed = 42;
        int port = 0;
    };

    struct Clock {
        double time; // seconds
        double stepLength; // seconds
    };

    virtual ~SumoSession() = default;
    virtual Clock open(const Options& options) = 0;
    virtual SumoObservation advance() = 0;
    virtual void setSpeed(const std::string& id, std::optional<double> speed) = 0;
    virtual void close() noexcept = 0;
};

} // namespace inet

#endif
