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

/**
 * Dynamically creates and deletes OMNeT++ host modules for equipped SUMO vehicles and pedestrians.
 *
 * Subscribes to SumoScenarioManager::stepCompletedSignal to instantiate network
 * nodes when filtered/selected vehicles or pedestrians enter the simulation and
 * remove them upon arrival or departure.
 */
class INET_API SumoNodeManager : public SimpleModule, public cListener
{
  protected:
    ModuleRefByPar<SumoScenarioManager> manager; ///< Reference to the coordinating SumoScenarioManager module.
    cModuleType *hostType = nullptr; ///< OMNeT++ module type instantiated for equipped vehicles, or `nullptr`.
    cModuleType *pedestrianHostType = nullptr; ///< OMNeT++ module type instantiated for pedestrians, or `nullptr`.
    std::map<std::string, int> hostModuleIds; ///< Active vehicle host module IDs keyed by SUMO vehicle ID.
    std::map<std::string, int> pedestrianHostModuleIds; ///< Active pedestrian host module IDs keyed by SUMO person ID.
    std::set<std::string> pedestrianIds; ///< Optional allowlist of SUMO person IDs; empty accepts all.
    std::set<std::string> vehicleIds; ///< Optional allowlist of SUMO vehicle IDs; empty accepts all.
    std::set<std::string> vehicleTypeIds; ///< Optional allowlist of SUMO vehicle type IDs; empty accepts all.
    std::set<std::string> unequippedVehicleIds; ///< Cache of vehicle IDs rejected by deterministic equipment sampling.
    double equipmentRate = 1; ///< Fraction of eligible vehicles instantiated as equipped OMNeT++ hosts, in `[0, 1]`.
    uint32_t equipmentSeed = 0; ///< Seed combined with each vehicle ID for deterministic equipment sampling.

    /**
     * Resolves host module types, parses allowlists and equipment rate parameters, and subscribes to step signals.
     */
    virtual void initialize() override;

    /**
     * Synchronizes dynamic vehicle and pedestrian host modules with the latest SUMO snapshot.
     *
     * @param source Emitting component (SumoScenarioManager).
     * @param signal Emitted signal identifier (`stepCompletedSignal`).
     * @param time Simulation time payload of the step.
     * @param details Optional signal details object (unused).
     */
    virtual void receiveSignal(cComponent *source, simsignal_t signal, const SimTime& time, cObject *details) override;

    /**
     * Instantiates, configures, and initializes a new OMNeT++ host submodule for a SUMO entity.
     *
     * @param type OMNeT++ module type to instantiate.
     * @param vectorName Name of the parent submodule vector (`"vehicle"` or `"pedestrian"`).
     * @param idParameter Name of the host parameter storing the SUMO ID (`"vehicleId"` or `"personId"`).
     * @param id SUMO vehicle or person identifier.
     * @return Module ID of the newly created host.
     */
    int createHost(cModuleType& type, const char *vectorName, const char *idParameter, const std::string& id);

    /**
     * Unbinds, finishes, and deletes a host module when its SUMO entity leaves the simulation.
     *
     * @param hosts Map holding active host module IDs keyed by SUMO ID.
     * @param entry Iterator pointing to the entry to remove.
     * @param pedestrian True for a pedestrian host, false for a vehicle host.
     */
    void removeHost(std::map<std::string, int>& hosts, std::map<std::string, int>::iterator entry, bool pedestrian);

    /**
     * Evaluates allowlists and deterministic equipment sampling for a candidate vehicle.
     *
     * @param vehicleId SUMO vehicle identifier.
     * @param typeId SUMO vehicle type identifier.
     * @return True if an OMNeT++ host module should be created for this vehicle.
     */
    bool selectVehicle(const std::string& vehicleId, const std::string& typeId);

  public:
    /**
     * Unsubscribes from SumoScenarioManager::stepCompletedSignal if still subscribed.
     */
    virtual ~SumoNodeManager() override;

    /**
     * Looks up a live equipped host module ID from its SUMO vehicle ID.
     *
     * @param vehicleId SUMO vehicle identifier.
     * @return Live OMNeT++ module ID, or `-1` if absent.
     */
    int getHostModuleId(const std::string& vehicleId) const;
};

} // namespace inet

#endif
