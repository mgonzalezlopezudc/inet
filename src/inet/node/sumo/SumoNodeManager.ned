//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.node.sumo;

import inet.common.SimpleModule;

// Creates one host in its parent's vehicle vector for each selected SUMO vehicle.
simple SumoNodeManager extends SimpleModule
{
    parameters:
        string sumoManagerModule = default("^.sumoManager");
        string hostType; // Fully qualified NED type with vehicleId, sumoManagerModule, and a SumoMobility submodule
        string vehicleIds = default(""); // Space-separated vehicle IDs, empty accepts all IDs
        string vehicleTypeIds = default(""); // Space-separated initial SUMO vehicle types, empty accepts all types
        double equipmentRate = default(1); // Per-vehicle probability after ID and type selection
        int equipmentSeed = default(0); // Independent 32-bit seed for vehicle selection
        @class(SumoNodeManager);
        @display("i=block/control");
}
