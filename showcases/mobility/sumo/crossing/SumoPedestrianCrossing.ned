//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.crossing;

import inet.showcases.mobility.sumo.trafficlights.SumoTrafficLights;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

network SumoPedestrianCrossing extends SumoTrafficLights
{
    parameters:
        @display("bgb=405,455");
    submodules:
        sceneVisualizer: SceneCanvasVisualizer {
            @display("p=335,20;is=s");
        }
}
