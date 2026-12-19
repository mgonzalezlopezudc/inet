//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.dynamic;

import inet.node.inet.AdhocHost;

module SumoAdhocHost extends AdhocHost
{
    parameters:
        string vehicleId;
        string sumoManagerModule;
        mobility.typename = "SumoMobility";
        mobility.updateDisplayStringIconRotation = default(true);
        mobility.vehicleId = this.vehicleId;
        mobility.sumoManagerModule = this.sumoManagerModule;
        mobility.initialX = 0m;
        mobility.initialY = 0m;
        mobility.maxSpeed = default(20mps);
        ipv4.configurator.typename = "HostAutoConfigurator";
        ipv4.configurator.interfaces = "wlan0";
        ipv4.configurator.netmask = "255.255.0.0";
        ipv4.ip.limitedBroadcast = true;
        wlan[0].address = "auto";
        @display("i=automotive/realistic/vehicle");
}
