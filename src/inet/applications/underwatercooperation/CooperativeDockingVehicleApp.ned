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
        bool adaptiveCharging = default(false);
        double maxAdaptiveChargeDuration @unit(s) = default(20s);
        double minAdaptiveChargeDuration @unit(s) = default(0s);
        double chargingEnergyMargin @unit(J) = default(0J);
        string energySinkModule;
        bool retryAfterTimeout = default(true);
        bool reliableDocking = default(false);
        double retryInterval @unit(s) = default(1s);
        int maxRetries = default(3); // Retransmissions after the initial message, 0..10000.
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
        @signal[chargeTargetEnergy](type=double);
        @statistic[chargeTargetEnergy](source=chargeTargetEnergy; unit=J; record=vector);
        @signal[chargeAvailableEnergy](type=double);
        @statistic[chargeAvailableEnergy](source=chargeAvailableEnergy; unit=J; record=vector);
        @signal[selectedChargeDuration](type=double);
        @statistic[selectedChargeDuration](source=selectedChargeDuration; unit=s; record=vector);
        @signal[chargeTimeLimit](type=double);
        @statistic[chargeTimeLimit](source=chargeTimeLimit; unit=s; record=vector);
        @signal[dockMessageSent](type=long);
        @statistic[dockMessageSent](source=dockMessageSent; record=vector);
        @signal[dockMessageReceived](type=long);
        @statistic[dockMessageReceived](source=dockMessageReceived; record=vector);
        @signal[dockRetry](type=long);
        @statistic[dockRetry](source=dockRetry; record=vector);
        @display("i=maritime/fleet_autonomy");
}
