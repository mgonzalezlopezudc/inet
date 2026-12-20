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
        object departureWaypoint = default([]); // Optional clearance waypoint beyond the approach.
        object missionWaypoint = default([]); // Optional survey target and subsequent return.
        object missionReturnWaypoint = default([]);
        object surveyedApproach = default([]); // Local chart, used to estimate energy before requesting.
        object surveyedBerth = default([]);
        bool energyAware = default(true);
        double propulsionPower @unit(W) = default(0W);
        double hotelPower @unit(W) = default(0W);
        double radioPowerBudget @unit(W) = default(0W); // Planning allowance, actual radio consumption is separate.
        double energyReserve @unit(J) = default(0J);
        double waitingEnergyBudget @unit(J) = default(0J);
        messageLength = 65B;
        @class(CooperativeDockingVehicleApp);
        @signal[dockState](type=long);
        @statistic[dockState](source=dockState; record=vector);
        @signal[powerGenerationChanged](type=double);
        @statistic[chargingPower](source=powerGenerationChanged; unit=W; record=vector);
        @signal[powerConsumptionChanged](type=double);
        @statistic[vehiclePower](source=powerConsumptionChanged; unit=W; record=vector);
        @signal[missionEnergyRequired](type=double);
        @statistic[missionEnergyRequired](source=missionEnergyRequired; unit=J; record=vector);
        @signal[missionEnergyAvailable](type=double);
        @statistic[missionEnergyAvailable](source=missionEnergyAvailable; unit=J; record=vector);
}
