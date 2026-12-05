//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSCENARIOMANAGER_H
#define __INET_SUMOSCENARIOMANAGER_H

#include <memory>

#include "inet/common/SimpleModule.h"
#include "inet/mobility/sumo/SumoSession.h"

namespace inet {

class SumoMobility;

class INET_API SumoScenarioManager : public SimpleModule
{
  public:
    static const simsignal_t stepCompletedSignal;

    struct Snapshot {
        simtime_t time;
        std::map<std::string, SumoVehicleState> vehicles;
        std::vector<std::string> departed;
        std::vector<std::string> arrived;
    };

  protected:
    std::unique_ptr<SumoSession> session;
    Snapshot snapshot;
    std::map<std::string, SumoMobility *> mobilityBindings;
    simtime_t stepLength;
    cMessage *stepTimer = nullptr;

    virtual std::unique_ptr<SumoSession> createSession() const;
    virtual void initialize() override;
    virtual void handleMessage(cMessage *message) override;
    virtual void finish() override;

    Snapshot validateObservation(SumoObservation&& observation, simtime_t expectedTime) const;
    void commitSnapshot(Snapshot&& next);

  public:
    virtual ~SumoScenarioManager() override;
    void bindMobility(const std::string& vehicleId, SumoMobility& mobility);
    void unbindMobility(const std::string& vehicleId, const SumoMobility& mobility);
    bool isVehicleBound(const std::string& vehicleId) const { return mobilityBindings.count(vehicleId) != 0; }
    const Snapshot& getSnapshot() const { return snapshot; }
};

} // namespace inet

#endif
