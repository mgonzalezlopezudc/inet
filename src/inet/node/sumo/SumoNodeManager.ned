//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.node.sumo;

import inet.common.SimpleModule;

// Creates one host in its parent's vehicle vector for each sampled SUMO vehicle.
simple SumoNodeManager extends SimpleModule
{
    parameters:
        string sumoManagerModule = default("^.sumoManager");
        string hostType; // Fully qualified NED type with vehicleId, sumoManagerModule, and a SumoMobility submodule
        @class(SumoNodeManager);
        @display("i=block/control");
}
