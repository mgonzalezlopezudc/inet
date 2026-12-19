//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.crossing;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.AdhocHost;
import inet.node.sumo.SumoNodeManager;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;

network SumoSignalAdvisoryCrossing extends SumoPedestrianCrossing
{
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=35,55;is=s");
        }
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=95,55;is=s");
        }
        nodeManager: SumoNodeManager {
            hostType = default("inet.showcases.mobility.sumo.dynamic.SumoAdhocHost");
            @display("p=185,55;is=s");
        }
        roadsideUnit: AdhocHost {
            @display("i=automotive/realistic/roadside");
        }
}
