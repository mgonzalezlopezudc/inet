// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// Synchronized, non-Byzantine peers elect a leader by a roster majority.
simple CooperativeFleetFormationApp extends UdpBasicApp
{
    parameters:
        string roster = default("node[0] node[1] node[2]"); // Ordered module names; the index is the member rank.
        object offsets = default([0,0,0,-4,-3,0,-4,3,0]); // Flat [x,y,z,...] Cartesian offsets in metres.
        object objective = default([50,0,-10]); // [x,y,z] in metres.
        double stepDistance @unit(m) = default(3m);
        double epoch @unit(s) = default(1s);
        double roundPeriod @unit(s) = default(10s);
        double slotDuration @unit(s) = default(1s);
        double votePhase @unit(s) = default(4s);
        double decisionOffset @unit(s) = default(8s);
        startTime = this.epoch;
        sendInterval = this.roundPeriod;
        destAddresses = "255.255.255.255";
        receiveBroadcast = true;
        messageLength = 30B;
        @class(CooperativeFleetFormationApp);
        @display("i=maritime/fleet_autonomy");
        @signal[roundStarted](type=long);
        @signal[heartbeatReceived](type=long);
        @signal[voteSent](type=long);
        @signal[voteReceived](type=long);
        @signal[leaderSelected](type=long);
        @signal[commandedX](type=double);
        @signal[commandedY](type=double);
        @signal[commandedZ](type=double);
        @signal[positionX](type=double);
        @signal[positionY](type=double);
        @signal[positionZ](type=double);
        @statistic[roundStarted](record=vector);
        @statistic[heartbeatReceived](record=vector);
        @statistic[voteSent](record=vector);
        @statistic[voteReceived](record=vector);
        @statistic[leaderSelected](record=vector);
        @statistic[commandedX](unit=m; record=vector);
        @statistic[commandedY](unit=m; record=vector);
        @statistic[commandedZ](unit=m; record=vector);
        @statistic[positionX](unit=m; record=vector);
        @statistic[positionY](unit=m; record=vector);
        @statistic[positionZ](unit=m; record=vector);
}
