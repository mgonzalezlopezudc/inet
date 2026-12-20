// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// One stationary berth grants time-limited reservations to configured vehicles.
simple CooperativeDockApp extends UdpBasicApp
{
    parameters:
        object approachOffset = default([-3,0,0]); // Entry waypoint relative to berth.
        double maxLease @unit(s) = default(20s);
        double arrivalTolerance @unit(m) = default(0.01m);
        int maxPendingRequests = default(8);
        string priorityPeers = default(""); // Configured peer names served first among waiting requests.
        double grantGuard @unit(s) = default(20ms); // Guard before granting a queued request.
        messageLength = 65B;
        @class(CooperativeDockApp);
        @signal[dockState](type=long);
        @statistic[dockState](source=dockState; record=vector);
        @signal[queueLength](type=long);
        @statistic[queueLength](source=queueLength; record=vector);
        @signal[reservationWait](type=double);
        @statistic[reservationWait](source=reservationWait; unit=s; record=vector);
}
