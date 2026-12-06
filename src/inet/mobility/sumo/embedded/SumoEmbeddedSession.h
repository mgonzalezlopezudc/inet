//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOEMBEDDEDSESSION_H
#define __INET_SUMOEMBEDDEDSESSION_H

#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

class INET_API SumoEmbeddedSession : public SumoSession
{
  private:
    void checkOpen(const char *operation) const;

  public:
    virtual ~SumoEmbeddedSession() override;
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
