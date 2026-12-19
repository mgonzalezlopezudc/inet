//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5.sumo;

import inet.applications.its.sumo.CorridorPriorityApp;
import inet.visualizer.canvas.sumo.traffic.SumoTrafficLightCanvasVisualizer;

module SumoPriorityVehicle extends SumoItsVehicle
{
    parameters:
        stationId = this.vehicleId == "emergency" ? 501 : 502 + index;
}

// Two signals share an emergency corridor. Ordinary vehicles cross it at
// right angles and follow SUMO's regular traffic-light model.
network ItsG5Priority extends ItsG5Sumo
{
    parameters:
        bool priorityEnabled = default(true);
        exchangeVisualizer.panelPosition = "220 610";
        @display("bgb=830,710,#edf4f4");
        nodeManager.hostType = "inet.showcases.wireless.itsg5.sumo.SumoPriorityVehicle";
    submodules:
        priority: CorridorPriorityApp if priorityEnabled {
            emergencyStationId = default(501);
            lightIds = "first second";
            firstStopLineX = 94.4m;
            spacing = 60m;
            roadY = 100m;
            @display("p=70,170;is=vs");
        }
        lightVisualizer: SumoTrafficLightCanvasVisualizer { @display("p=751,170;is=vs"); }
}
