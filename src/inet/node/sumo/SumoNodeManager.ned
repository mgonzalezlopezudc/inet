//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.node.sumo;

import inet.common.SimpleModule;

//
// Dynamically creates and deletes OMNeT++ host modules for selected SUMO vehicles and pedestrians.
//
// Subscribes to `stepCompleted` on ~SumoScenarioManager and manages `vehicle[]`
// and `pedestrian[]` submodule vectors on its parent module as road users
// enter and leave the SUMO simulation. Vehicles can be filtered by explicit ID,
// initial SUMO vehicle type, and deterministic per-vehicle `equipmentRate`
// sampling (seeded by `equipmentSeed` combined with the vehicle ID so selection
// does not depend on entry order). Pedestrian host creation requires
// `observePedestrians = true` on ~SumoScenarioManager.
//
// @see ~SumoScenarioManager, ~SumoMobility, ~SumoPedestrianMobility
//
simple SumoNodeManager extends SimpleModule
{
    parameters:
        string sumoManagerModule = default("^.sumoManager"); // Module path of the coordinating ~SumoScenarioManager
        string hostType = default(""); // Fully qualified NED type for vehicles with `vehicleId`, `sumoManagerModule`, and a ~SumoMobility submodule named `mobility` (empty disables vehicle hosts)
        string pedestrianHostType = default(""); // Fully qualified NED type for pedestrians with `personId`, `sumoManagerModule`, and a ~SumoPedestrianMobility submodule named `mobility` (empty disables pedestrian hosts)
        string pedestrianIds = default(""); // Space-separated allowlist of SUMO person IDs; empty accepts all observed pedestrians
        string vehicleIds = default(""); // Space-separated allowlist of SUMO vehicle IDs; empty accepts all vehicle IDs
        string vehicleTypeIds = default(""); // Space-separated allowlist of initial SUMO vehicle type IDs; empty accepts all types
        double equipmentRate = default(1); // Per-vehicle selection probability in [0, 1] applied after `vehicleIds` and `vehicleTypeIds` filtering
        int equipmentSeed = default(0); // Unsigned 32-bit seed combined with each vehicle ID for deterministic `equipmentRate` sampling
        @class(SumoNodeManager);
        @display("i=block/control");
}
