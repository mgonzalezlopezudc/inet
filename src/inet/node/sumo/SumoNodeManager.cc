//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/node/sumo/SumoNodeManager.h"

#include <cmath>
#include <limits>
#include <random>

#include "inet/common/scenario/ScenarioManager.h"
#include "inet/mobility/sumo/SumoMobility.h"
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
    hostType = cModuleType::get(par("hostType").stringValue());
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
    manager->subscribe(SumoScenarioManager::stepCompletedSignal, this);
}

void SumoNodeManager::receiveSignal(cComponent *source, simsignal_t signal, const SimTime& time, cObject *details)
{
    Enter_Method_Silent();
    const auto& snapshot = manager->getSnapshot();
    for (const auto& vehicleId : snapshot.arrived) {
        removeHost(vehicleId);
        unequippedVehicleIds.erase(vehicleId);
    }
    for (const auto& [vehicleId, sample] : snapshot.vehicles) {
        if (hostModuleIds.count(vehicleId) == 0 && selectVehicle(vehicleId, sample.typeId))
            createHost(vehicleId);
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

void SumoNodeManager::createHost(const std::string& vehicleId)
{
    auto parent = getParentModule();
    int index = parent->getSubmoduleVectorSize("vehicle");
    parent->setSubmoduleVectorSize("vehicle", index + 1);
    auto host = hostType->create("vehicle", parent, index);
    host->par("vehicleId").setStringValue(vehicleId);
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
    hostModuleIds.emplace(vehicleId, host->getId());
    EV_DETAIL << "SUMO created host " << vehicleId << " " << host->getId() << endl;
}

void SumoNodeManager::removeHost(const std::string& vehicleId)
{
    auto entry = hostModuleIds.find(vehicleId);
    if (entry == hostModuleIds.end())
        return;

    auto host = getSimulation()->getModule(entry->second);
    if (host == nullptr)
        throw cRuntimeError("SUMO host for vehicle '%s' was deleted outside its node manager", vehicleId.c_str());
    auto mobility = check_and_cast<SumoMobility *>(host->getSubmodule("mobility"));
    mobility->unbind();
    hostModuleIds.erase(entry);
    host->callFinish();
    host->deleteModule();
    EV_DETAIL << "SUMO removed host " << vehicleId << endl;
}

int SumoNodeManager::getHostModuleId(const std::string& vehicleId) const
{
    auto entry = hostModuleIds.find(vehicleId);
    return entry == hostModuleIds.end() ? -1 : entry->second;
}

} // namespace inet
