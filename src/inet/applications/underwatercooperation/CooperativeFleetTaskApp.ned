// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// Honest peers share the same ordered roster, tasks, and epoch configuration.
simple CooperativeFleetTaskApp extends UdpBasicApp
{
    parameters:
        string roster = default("vehicle[0] vehicle[1] vehicle[2]"); // Ordered module names, one per vehicle.
        object task0 = default([10,0,-10]);
        object task1 = default([10,10,-10]);
        object task2 = default([10,20,-10]);
        double travelBudget @unit(m) = default(-1m); // Negative means unlimited.
        string energyStorageModule = default(""); // Optional path to IEpEnergyStorage.
        double energyPerMetre @unit(J) = default(1J); // Estimated energy to travel one metre.
        double energyReserve @unit(J) = default(0J);
        double epoch @unit(s) = default(1s);
        double roundPeriod @unit(s) = default(15s);
        double slotDuration @unit(s) = default(0.5s);
        double decisionOffset @unit(s) = default(2s);
        startTime = this.epoch;
        sendInterval = this.roundPeriod;
        destAddresses = "255.255.255.255";
        receiveBroadcast = true;
        messageLength = 29B;
        @class(CooperativeFleetTaskApp);
        @display("i=maritime/fleet_autonomy");
        @signal[taskSelected](type=long);
        @statistic[taskSelected](source=taskSelected; record=vector);
        @signal[bidReceived](type=long);
        @statistic[bidReceived](source=bidReceived; record=vector);
        @signal[roundX](type=double);
        @signal[roundY](type=double);
        @signal[roundZ](type=double);
        @statistic[roundX](source=roundX; record=vector; unit=m);
        @statistic[roundY](source=roundY; record=vector; unit=m);
        @statistic[roundZ](source=roundZ; record=vector; unit=m);
}
