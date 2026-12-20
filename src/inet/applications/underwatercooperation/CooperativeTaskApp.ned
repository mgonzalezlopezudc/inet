// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// Two synchronized peers exchange one immutable bid per round.
simple CooperativeTaskApp extends UdpBasicApp
{
    parameters:
        int rank; // Distinct ranks 0 and 1.
        object task0; // Cartesian [x,y,z] in metres, common to both peers.
        object task1;
        double epoch @unit(s);
        double roundPeriod @unit(s);
        double bidOffset @unit(s);
        double decisionOffset @unit(s);
        startTime = this.epoch;
        sendInterval = this.roundPeriod;
        messageLength = 21B;
        @class(CooperativeTaskApp);
        @signal[taskSelected](type=long); // -1 when the peer bid is missing.
        @statistic[taskSelected](source=taskSelected; record=vector);
        @signal[bidReceived](type=long);
        @statistic[bidReceived](source=bidReceived; record=vector);
        @display("i=maritime/fleet_autonomy");
}
