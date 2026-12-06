//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.node.sumo;

import inet.common.SimpleModule;

// Creates hosts in the parent's vehicle and pedestrian vectors for selected SUMO traffic.
simple SumoNodeManager extends SimpleModule
{
    parameters:
        string sumoManagerModule = default("^.sumoManager");
        string hostType = default(""); // Fully qualified NED type with vehicleId, sumoManagerModule, and a SumoMobility submodule named mobility
        string pedestrianHostType = default(""); // Fully qualified NED type with personId, sumoManagerModule, and a SumoPedestrianMobility submodule named mobility
        string pedestrianIds = default(""); // Space-separated person IDs, empty accepts all usable samples
        string vehicleIds = default(""); // Space-separated vehicle IDs, empty accepts all IDs
        string vehicleTypeIds = default(""); // Space-separated initial SUMO vehicle types, empty accepts all types
        double equipmentRate = default(1); // Per-vehicle probability after ID and type selection
        int equipmentSeed = default(0); // Independent 32-bit seed for vehicle selection
        @class(SumoNodeManager);
        @display("i=block/control");
}
