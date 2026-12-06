//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.shadowing;

import inet.environment.common.PhysicalEnvironment;
import inet.showcases.mobility.sumo.roadside.SumoRoadsideTelemetry;
import inet.visualizer.canvas.environment.PhysicalEnvironmentCanvasVisualizer;

network SumoBuildingShadow extends SumoRoadsideTelemetry
{
    submodules:
        physicalEnvironment: PhysicalEnvironment {
            @display("p=115,202;is=s");
        }
        environmentVisualizer: PhysicalEnvironmentCanvasVisualizer {
            @display("p=395,202;is=s");
        }
}
