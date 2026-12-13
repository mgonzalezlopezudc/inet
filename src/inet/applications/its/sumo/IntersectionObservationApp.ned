//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

//
// Vehicle-side observer correlating received MAPEM topologies and SPATEM states.
//
// Subscribes to `mapemReceived` on ~MapemService and `spatemReceived` on
// ~SpatemService for `sourceStationId`, matches the configured `ingressLane` to
// `egressLane` connection to its controlling signal group, verifies geometry
// revision consistency and `maxSpatemAge` freshness, and emits the movement's
// phase, minimum end-time bound, and observation age signals (and `-1` when
// unavailable or stale).
//
// @see ~MapemService, ~SpatemService, ~SumoIntersectionStateProvider
//
simple IntersectionObservationApp extends SimpleModule
{
    parameters:
        string mapemModule = default("^.mapem"); // Module path to the local ~MapemService receiving intersection topologies.
        string spatemModule = default("^.spatem"); // Module path to the local ~SpatemService receiving signal phase states.
        int sourceStationId; // ITS station ID of the target roadside unit whose MAPEM and SPATEM messages are observed.
        int ingressLane; // Ingress approach lane ID (1..254) of the observed intersection movement.
        int egressLane; // Egress departure lane ID (1..254) of the observed intersection movement.
        int utcOriginMilliseconds; // UTC timestamp in milliseconds since the start of the year corresponding to simulation time `t = 0`.
        double maxSpatemAge @unit(s) = default(300ms); // Maximum age after SPATEM publication before the observation expires as stale.
        @class(IntersectionObservationApp);
        @display("i=block/app");
        @signal[movementPhase](type=long); // Observed `MovementPhase` code (0..9), or `-1` when no compatible fresh forecast is available.
        @signal[movementTimingBound](type=simtime_t); // Minimum phase end time as an absolute simulation time, or `-1s` when unavailable.
        @signal[movementObservationAge](type=simtime_t); // Elapsed time since SPATEM publication at observation, or `-1s` when unavailable.
        @statistic[movementPhase](record=vector; interpolationmode=sample-hold); // Recorded time series of observed movement phase codes.
        @statistic[movementTimingBound](record=vector; interpolationmode=sample-hold); // Recorded time series of minimum phase end-time bounds.
        @statistic[movementObservationAge](record=vector); // Recorded SPATEM observation ages.
}
