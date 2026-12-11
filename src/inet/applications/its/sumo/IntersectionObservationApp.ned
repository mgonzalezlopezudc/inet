//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

simple IntersectionObservationApp extends SimpleModule
{
    parameters:
        string mapemModule = default("^.mapem");
        string spatemModule = default("^.spatem");
        int sourceStationId;
        int ingressLane;
        int egressLane;
        int utcOriginMilliseconds;
        double maxSpatemAge @unit(s) = default(300ms);
        @class(IntersectionObservationApp);
        @display("i=block/app");
        @signal[movementPhase](type=long); // -1 when no compatible fresh forecast is available
        @signal[movementTimingBound](type=simtime_t); // absolute simulation time, or -1
        @signal[movementObservationAge](type=simtime_t); // age at observation, or -1
        @statistic[movementPhase](record=vector; interpolationmode=sample-hold);
        @statistic[movementTimingBound](record=vector; interpolationmode=sample-hold);
        @statistic[movementObservationAge](record=vector);
}
