//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5.sumo;

import inet.applications.its.sumo.IntersectionObservationApp;
import inet.applications.its.sumo.SumoIntersectionStateProvider;
import inet.visualizer.canvas.sumo.traffic.SumoTrafficLightCanvasVisualizer;

module SumoIntersectionVehicle extends SumoItsVehicle
{
    parameters:
        int utcOriginMilliseconds = parent.utcOriginMilliseconds;
        mapemEnabled = true;
        spatemEnabled = true;
    submodules:
        observer: IntersectionObservationApp {
            sourceStationId = 100;
            ingressLane = parent.vehicleId == "west" ? 1 : 2;
            egressLane = 3;
            utcOriginMilliseconds = parent.utcOriginMilliseconds;
            managerModule = parent.sumoManagerModule;
            lightId = "crossing";
            linkIndex = parent.vehicleId == "west" ? 1 : 0;
        }
}

network ItsG5Intersection extends ItsG5Sumo
{
    parameters:
        bool intersectionProviderEnabled = default(true);
        int utcOriginMilliseconds = default(3599500);
        nodeManager.hostType = "inet.showcases.wireless.itsg5.sumo.SumoIntersectionVehicle";
        roadside.mapemEnabled = true;
        roadside.spatemEnabled = true;
        exchangeVisualizer.displayIntersectionMessages = true;
        exchangeVisualizer.panelPosition = "20 610";
        @display("bgb=830,710,#edf4f4");
        provider.utcOriginMilliseconds = this.utcOriginMilliseconds;
    submodules:
        provider: SumoIntersectionStateProvider if intersectionProviderEnabled { @display("p=70,170;is=vs"); }
        lightVisualizer: SumoTrafficLightCanvasVisualizer { @display("p=751,170;is=vs"); }
}
