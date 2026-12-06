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

struct SumoUpcomingSignal
{
    std::string id;
    int linkIndex;
    double distance; // metres along the route
    char state;
};

struct SumoVehicleApproach
{
    std::string edgeId;
    std::string laneId;
    std::optional<double> lanePosition; // metres from the start of the lane
    std::optional<SumoUpcomingSignal> signal;
};

struct SumoVehicleState
{
    Coord position;
    double heading; // SUMO navigation angle in degrees
    double speed; // m/s
    double acceleration; // m/s², along the heading
    std::string typeId = {};
    std::optional<SumoVehicleApproach> approach = std::nullopt;
};

struct SumoSignalTiming
{
    std::string programId;
    int phaseIndex;
    double nextSwitch; // absolute SUMO time in seconds
};

struct SumoPedestrianState
{
    Coord position;
    double heading; // SUMO navigation angle in degrees
    double speed; // m/s
    std::string edgeId;
};

struct SumoPedestrianObservation
{
    std::map<std::string, SumoPedestrianState> samples;
    std::vector<std::string> departed;
    std::vector<std::string> arrived;
};

struct SumoLaneAreaCounts
{
    int vehicles;
    int halting;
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
    virtual SumoObservation advance(bool observeVehicleLanes = false) = 0;
    virtual SumoPedestrianObservation readPedestrianObservation();
    virtual std::string getVehicleTypeId(const std::string& id);
    virtual std::string getTrafficLightState(const std::string& id) = 0;
    virtual SumoSignalTiming getTrafficLightTiming(const std::string& id);
    virtual SumoLaneAreaCounts getLaneAreaCounts(const std::string& id);
    virtual void setSpeed(const std::string& id, std::optional<double> speed) = 0;
    virtual void setRoute(const std::string& id, const std::vector<std::string>& edges);
    virtual void setTrafficLightPhase(const std::string& id, int phaseIndex);
    virtual void close() noexcept = 0;
};

} // namespace inet

#endif
