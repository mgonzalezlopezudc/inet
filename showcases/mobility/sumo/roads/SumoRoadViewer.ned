//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.roads;

import inet.visualizer.canvas.sumo.SumoRoadNetworkCanvasVisualizer;

network SumoRoadViewer
{
    parameters:
        @display("bgb=470,315,#edf2eb,#aab6ab");
    submodules:
        roadVisualizer: SumoRoadNetworkCanvasVisualizer {
            @display("p=35,30");
        }
}
