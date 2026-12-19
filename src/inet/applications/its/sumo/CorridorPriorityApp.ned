//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

//
// Roadside emergency priority for one eastbound run on a straight corridor.
// Each fresh CAM from the configured station acts as a priority request.
// A single controller coordinates consecutive, equally spaced stop lines.
// The SUMO program must serve the side road at phase 0 (Gr), run its yellow
// at phase 1 (yr), then serve the main road (rG). Only the side-road green
// can be cut short. The existing program supplies all clearance times.
//
// This models a local policy, without an emergency-service wire extension.
// Observe the configured controllers and their timing in ~SumoScenarioManager.
//
simple CorridorPriorityApp extends SimpleModule
{
    parameters:
        string managerModule = default("^.sumoManager"); // Coordinator of the simulated traffic signals.
        string camModule = default("^.roadside.cam"); // CAM receiver at the roadside.
        string positionModule = default("^.roadside.position"); // Geographic coordinate and timestamp conversion.
        int emergencyStationId; // Station authorized for this traversal by the scenario.
        string lightIds; // Space-separated controller IDs in eastbound order.
        string programId = default("0"); // Expected SUMO priority-compatible program.
        double firstStopLineX @unit(m); // First stop line in scene coordinates.
        double spacing @unit(m); // Distance between consecutive stop lines.
        double roadY @unit(m); // Centre of the eastbound lane.
        double lateralTolerance @unit(m) = default(2m); // Maximum displacement from the lane centre.
        double advanceDistance @unit(m) = default(90m); // Request priority within this distance before each stop line.
        double maxCamAge @unit(s) = default(300ms); // Ignore older reports.
        @class(CorridorPriorityApp);
        @display("i=block/control");
        @signal[priorityRequested](type=long); // Zero-based index of the controller asked to start yellow.
        @statistic[priorityRequested](record=count,vector);
}
