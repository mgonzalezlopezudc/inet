//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.mobility.sumo.dynamic;

module SumoBroadcastHost extends SumoAdhocHost
{
    parameters:
        double sendDelay @unit(s) = default(50ms); // Relative to host creation
        numApps = 1;
        app[0].typename = this.vehicleId == "lead" ? "UdpBasicApp" : "UdpSink";
        app[0].startTime = this.vehicleId == "lead" ? (simTime() + this.sendDelay) : simTime();
        app[0].localPort = this.vehicleId == "lead" ? -1 : 5000;
}
