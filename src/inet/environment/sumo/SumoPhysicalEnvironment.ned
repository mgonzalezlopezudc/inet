//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.environment.sumo;

import inet.environment.common.PhysicalEnvironment;

// Adds the active SUMO passenger cars to the fixed environment. The two
// volumes per car are valid until the next SUMO step. No GUI is required.
module SumoPhysicalEnvironment extends PhysicalEnvironment
{
    parameters:
        string sumoManagerModule = default("^.sumoManager");
        @class(SumoPhysicalEnvironment);
}
