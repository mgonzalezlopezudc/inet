//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMONODEMANAGER_H
#define __INET_SUMONODEMANAGER_H

#include <map>
#include <set>
#include <string>

#include "inet/common/ModuleRefByPar.h"
#include "inet/common/SimpleModule.h"

namespace inet {

class SumoScenarioManager;

class INET_API SumoNodeManager : public SimpleModule, public cListener
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager;
    cModuleType *hostType = nullptr;
    cModuleType *pedestrianHostType = nullptr;
    std::map<std::string, int> hostModuleIds;
    std::map<std::string, int> pedestrianHostModuleIds;
    std::set<std::string> pedestrianIds;
    std::set<std::string> vehicleIds;
    std::set<std::string> vehicleTypeIds;
    std::set<std::string> unequippedVehicleIds;
    double equipmentRate = 1;
    uint32_t equipmentSeed = 0;

    virtual void initialize() override;
    virtual void receiveSignal(cComponent *source, simsignal_t signal, const SimTime& time, cObject *details) override;

    int createHost(cModuleType& type, const char *vectorName, const char *idParameter, const std::string& id);
    void removeHost(std::map<std::string, int>& hosts, std::map<std::string, int>::iterator entry, bool pedestrian);
    bool selectVehicle(const std::string& vehicleId, const std::string& typeId);

  public:
    virtual ~SumoNodeManager() override;
    // Look up a live equipped host from its SUMO vehicle ID. Returns -1 if absent.
    int getHostModuleId(const std::string& vehicleId) const;
};

} // namespace inet

#endif
