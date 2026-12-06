//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSESSION_H
#define __INET_SUMOSESSION_H

#include <atomic>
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

class INET_API SumoSession : public cObject
{
  private:
    static std::atomic<SumoSession *> activeSession;

  protected:
    void claimSession();
    void releaseSession() noexcept;
    bool ownsSession() const { return activeSession == this; }

  public:
    SumoSession() = default;
    SumoSession(const SumoSession&) = delete;
    SumoSession& operator=(const SumoSession&) = delete;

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
    virtual std::string getTrafficLightState(const std::string& id) = 0;
    virtual std::optional<double> getTrafficLightNextSwitch(const std::string& id) { return std::nullopt; }
    virtual void setSpeed(const std::string& id, std::optional<double> speed) = 0;
    virtual void close() noexcept = 0;
};

} // namespace inet

#endif
