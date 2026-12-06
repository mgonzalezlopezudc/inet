//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOTRACISESSION_H
#define __INET_SUMOTRACISESSION_H

#include <sys/types.h>

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

class INET_API SumoTraCISession : public SumoSession
{
  protected:
    pid_t child = -1;
    int childDescriptor = -1;
    bool connected = false;

    void reapChild() noexcept;
    void releaseClient() noexcept;
    template<typename Action> decltype(auto) call(const char *operation, Action action);

  public:
    SumoTraCISession() = default;
    SumoTraCISession(const SumoTraCISession&) = delete;
    SumoTraCISession& operator=(const SumoTraCISession&) = delete;
    virtual ~SumoTraCISession() override;
    virtual Clock open(const Options& options) override;
    virtual SumoObservation advance(bool observeVehicleLanes = false) override;
    virtual SumoPedestrianObservation readPedestrianObservation() override;
    virtual std::string getVehicleTypeId(const std::string& id) override;
    virtual std::string getTrafficLightState(const std::string& id) override;
    virtual SumoSignalTiming getTrafficLightTiming(const std::string& id) override;
    virtual SumoLaneAreaCounts getLaneAreaCounts(const std::string& id) override;
    virtual void setSpeed(const std::string& id, std::optional<double> speed) override;
    virtual void setRoute(const std::string& id, const std::vector<std::string>& edges) override;
    virtual void setTrafficLightPhase(const std::string& id, int phaseIndex) override;
    virtual void close() noexcept override;
};

} // namespace inet

#endif
