// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// One stationary berth grants a time-limited reservation to a configured vehicle.
simple CooperativeDockApp extends UdpBasicApp
{
    parameters:
        object approachOffset = default([-3,0,0]); // Entry waypoint relative to berth.
        double maxLease @unit(s) = default(20s);
        double arrivalTolerance @unit(m) = default(0.01m);
        messageLength = 65B;
        @class(CooperativeDockApp);
        @signal[dockState](type=long);
        @statistic[dockState](source=dockState; record=vector);
}
