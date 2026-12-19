// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.applications.udpapp.UdpBasicApp;

// Requests a berth, approaches and aligns, charges after arrival confirmation,
// then leaves along the approach leg and releases the reservation.
simple CooperativeDockingVehicleApp extends UdpBasicApp
{
    parameters:
        double leaseDuration @unit(s) = default(20s);
        double chargeDuration @unit(s) = default(5s);
        double chargingPower @unit(W) = default(3W);
        string energySinkModule;
        bool retryAfterTimeout = default(true);
        messageLength = 65B;
        @class(CooperativeDockingVehicleApp);
        @signal[dockState](type=long);
        @statistic[dockState](source=dockState; record=vector);
        @signal[powerGenerationChanged](type=double);
        @statistic[chargingPower](source=powerGenerationChanged; unit=W; record=vector);
}
