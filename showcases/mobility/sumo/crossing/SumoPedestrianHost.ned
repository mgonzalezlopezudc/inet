//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.crossing;

import inet.node.inet.AdhocHost;

module SumoPedestrianHost extends AdhocHost
{
    parameters:
        string personId;
        string sumoManagerModule;
        mobility.typename = "SumoPedestrianMobility";
        mobility.updateDisplayStringIconRotation = default(false); // Keep the side-view pedestrian upright.
        mobility.personId = this.personId;
        mobility.sumoManagerModule = this.sumoManagerModule;
        mobility.maxSpeed = default(3mps);
        ipv4.configurator.typename = "HostAutoConfigurator";
        ipv4.configurator.interfaces = "wlan0";
        ipv4.configurator.netmask = "255.255.0.0";
        ipv4.ip.limitedBroadcast = true;
        wlan[0].address = "auto";
        @display("i=automotive/realistic/pedestrian,#287ed1,45");
}
