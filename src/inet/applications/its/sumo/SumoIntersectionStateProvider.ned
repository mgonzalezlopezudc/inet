//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

simple SumoIntersectionStateProvider extends SimpleModule
{
    parameters:
        string managerModule = default("^.sumoManager");
        string mapemModule = default("^.roadside.mapem");
        string spatemModule = default("^.roadside.spatem");
        string coordinateSystemModule = default("^.coordinateSystem");
        int utcOriginMilliseconds;
        xml intersection;
        @class(SumoIntersectionStateProvider);
        @display("i=block/app");
}
