//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/node/sumo/SumoNodeManager.h"

#include <cmath>
#include <limits>
#include <random>

#include "inet/common/scenario/ScenarioManager.h"
#include "inet/mobility/sumo/SumoMobility.h"
#include "inet/mobility/sumo/SumoPedestrianMobility.h"
#include "inet/mobility/sumo/SumoScenarioManager.h"

namespace inet {

Define_Module(SumoNodeManager);

SumoNodeManager::~SumoNodeManager()
{
    if (manager && manager->isSubscribed(SumoScenarioManager::stepCompletedSignal, this))
        manager->unsubscribe(SumoScenarioManager::stepCompletedSignal, this);
}

void SumoNodeManager::initialize()
{
    SimpleModule::initialize();
    manager.reference(this, "sumoManagerModule", true);
    const auto vehicleTypeName = par("hostType").stdstringValue();
    const auto pedestrianTypeName = par("pedestrianHostType").stdstringValue();
    if (vehicleTypeName.empty() && pedestrianTypeName.empty())
        throw cRuntimeError("SUMO node manager requires hostType or pedestrianHostType");
    if (!vehicleTypeName.empty()) {
        hostType = cModuleType::get(vehicleTypeName.c_str());
        const auto ids = cStringTokenizer(par("vehicleIds")).asVector();
        vehicleIds.insert(ids.begin(), ids.end());
        const auto typeIds = cStringTokenizer(par("vehicleTypeIds")).asVector();
        vehicleTypeIds.insert(typeIds.begin(), typeIds.end());
        equipmentRate = par("equipmentRate");
        const auto seed = par("equipmentSeed").intValue();
        if (!std::isfinite(equipmentRate) || equipmentRate < 0 || equipmentRate > 1)
            throw cRuntimeError("SUMO equipmentRate must be finite and between 0 and 1");
        if (seed < 0 || seed > std::numeric_limits<uint32_t>::max())
            throw cRuntimeError("SUMO equipmentSeed must fit in an unsigned 32-bit integer");
        equipmentSeed = seed;
        if (!vehicleTypeIds.empty())
            manager->requestVehicleTypes();
        getParentModule()->addSubmoduleVector("vehicle", 0);
    }
    if (!pedestrianTypeName.empty()) {
        if (!manager->isPedestrianObservationEnabled())
            throw cRuntimeError("SUMO pedestrian host creation requires observePedestrians");
        pedestrianHostType = cModuleType::get(pedestrianTypeName.c_str());
        const auto ids = cStringTokenizer(par("pedestrianIds")).asVector();
        pedestrianIds.insert(ids.begin(), ids.end());
        getParentModule()->addSubmoduleVector("pedestrian", 0);
    }
    manager->subscribe(SumoScenarioManager::stepCompletedSignal, this);
}

void SumoNodeManager::receiveSignal(cComponent *source, simsignal_t signal, const SimTime& time, cObject *details)
{
    Enter_Method_Silent();
    const auto& snapshot = manager->getSnapshot();
    if (hostType != nullptr) {
        for (const auto& vehicleId : snapshot.arrived) {
            auto entry = hostModuleIds.find(vehicleId);
            if (entry != hostModuleIds.end())
                removeHost(hostModuleIds, entry, false);
            unequippedVehicleIds.erase(vehicleId);
        }
        for (const auto& [vehicleId, sample] : snapshot.vehicles) {
            if (hostModuleIds.count(vehicleId) == 0 && selectVehicle(vehicleId, sample.typeId)) {
                int moduleId = createHost(*hostType, "vehicle", "vehicleId", vehicleId);
                hostModuleIds.emplace(vehicleId, moduleId);
                EV_DETAIL << "SUMO created host " << vehicleId << " " << moduleId << endl;
            }
        }
    }
    if (pedestrianHostType != nullptr) {
        const auto& samples = snapshot.pedestrians.samples;
        for (auto entry = pedestrianHostModuleIds.begin(); entry != pedestrianHostModuleIds.end();) {
            auto host = entry++;
            if (samples.count(host->first) == 0)
                removeHost(pedestrianHostModuleIds, host, true);
        }
        for (const auto& [personId, sample] : samples) {
            if ((pedestrianIds.empty() || pedestrianIds.count(personId) != 0) &&
                pedestrianHostModuleIds.count(personId) == 0 && !manager->isPedestrianBound(personId))
            {
                int moduleId = createHost(*pedestrianHostType, "pedestrian", "personId", personId);
                pedestrianHostModuleIds.emplace(personId, moduleId);
                EV_DETAIL << "SUMO person created host " << personId << " " << moduleId << endl;
            }
        }
    }
}

bool SumoNodeManager::selectVehicle(const std::string& vehicleId, const std::string& typeId)
{
    if (equipmentRate == 0 || (!vehicleIds.empty() && vehicleIds.count(vehicleId) == 0) ||
        (!vehicleTypeIds.empty() && vehicleTypeIds.count(typeId) == 0))
        return false;
    if (equipmentRate == 1)
        return true;
    if (unequippedVehicleIds.count(vehicleId) != 0)
        return false;

    // The score depends on the ID, not on the order in which vehicles enter the network.
    std::vector<uint32_t> seedMaterial{equipmentSeed};
    for (unsigned char byte : vehicleId)
        seedMaterial.push_back(byte);
    std::seed_seq sequence(seedMaterial.begin(), seedMaterial.end());
    std::mt19937 generator(sequence);
    if (std::ldexp(static_cast<double>(generator()), -32) < equipmentRate)
        return true;
    unequippedVehicleIds.insert(vehicleId);
    return false;
}

int SumoNodeManager::createHost(cModuleType& type, const char *vectorName, const char *idParameter, const std::string& id)
{
    auto parent = getParentModule();
    int index = parent->getSubmoduleVectorSize(vectorName);
    parent->setSubmoduleVectorSize(vectorName, index + 1);
    auto host = type.create(vectorName, parent, index);
    host->par(idParameter).setStringValue(id);
    host->par("sumoManagerModule").setStringValue(manager->getFullPath());
    host->finalizeParameters();
    host->buildInside();

    cPreModuleInitNotification pre;
    pre.module = host;
    emit(POST_MODEL_CHANGE, &pre);
    host->scheduleStart(simTime());
    host->callInitialize();
    cPostModuleInitNotification post;
    post.module = host;
    emit(POST_MODEL_CHANGE, &post);
    return host->getId();
}

void SumoNodeManager::removeHost(std::map<std::string, int>& hosts, std::map<std::string, int>::iterator entry, bool pedestrian)
{
    std::string id = entry->first;
    auto host = getSimulation()->getModule(entry->second);
    if (host == nullptr)
        throw cRuntimeError("SUMO host for %s '%s' was deleted outside its node manager", pedestrian ? "person" : "vehicle", id.c_str());
    if (pedestrian)
        check_and_cast<SumoPedestrianMobility *>(host->getSubmodule("mobility"))->unbind();
    else
        check_and_cast<SumoMobility *>(host->getSubmodule("mobility"))->unbind();
    hosts.erase(entry);
    host->callFinish();
    host->deleteModule();
    EV_DETAIL << (pedestrian ? "SUMO person removed host " : "SUMO removed host ") << id << endl;
}

int SumoNodeManager::getHostModuleId(const std::string& vehicleId) const
{
    auto entry = hostModuleIds.find(vehicleId);
    return entry == hostModuleIds.end() ? -1 : entry->second;
}

} // namespace inet
