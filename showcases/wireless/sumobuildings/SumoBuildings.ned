//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.sumobuildings;

import inet.environment.common.PhysicalEnvironment;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.AdhocHost;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;
import inet.visualizer.canvas.environment.PhysicalEnvironmentCanvasVisualizer;

network SumoBuildings
{
    parameters:
        @display("bgb=240,140");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=25,25");
        }
        physicalEnvironment: PhysicalEnvironment {
            @display("p=95,25");
        }
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=160,25");
        }
        environmentVisualizer: PhysicalEnvironmentCanvasVisualizer {
            @display("p=210,25");
        }
        sender: AdhocHost;
        receiver: AdhocHost;
}
