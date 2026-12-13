//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

//
// Bridges SUMO traffic-light step snapshots into ETSI MAPEM and SPATEM publications.
//
// Parses an XML intersection topology description at initialization and listens
// to `stepCompleted` on ~SumoScenarioManager. On the first SUMO step, publishes
// the static lane topology via ~MapemService; on every step, translates the
// SUMO traffic light state and next switch timing into fixed-time SPATEM
// movement phases and publishes them via ~SpatemService.
//
// @see ~MapemService, ~SpatemService, ~IntersectionObservationApp, ~SumoScenarioManager, ~IGeographicCoordinateSystem
//
simple SumoIntersectionStateProvider extends SimpleModule
{
    parameters:
        string managerModule = default("^.sumoManager"); // Module path to ~SumoScenarioManager emitting `stepCompleted` and traffic-light snapshots.
        string mapemModule = default("^.roadside.mapem"); // Module path to the RSU ~MapemService publishing the static intersection topology.
        string spatemModule = default("^.roadside.spatem"); // Module path to the RSU ~SpatemService publishing per-step signal phase updates.
        string coordinateSystemModule = default("^.coordinateSystem"); // Module path to ~IGeographicCoordinateSystem converting scene `(x, y)` to WGS-84.
        int utcOriginMilliseconds; // UTC timestamp in milliseconds since the start of the year corresponding to simulation time `t = 0`.
        xml intersection; // XML intersection definition (`light`, `id`, optional `region`, `revision`, `x`, `y`, `<lane>`, `<node>`, `<connection>`).
        @class(SumoIntersectionStateProvider);
        @display("i=block/app");
}
