// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.maritime.MarineObservationGateway;

// Shares the observation FIFO and pace between UDP and acknowledged TER.
simple MarineMultiBearerGateway extends MarineObservationGateway
{
    parameters:
        udpOldestFirstInterval = default(0);
        bool exactRecordSelection = default(false); // Select one queue record before scoring its bearers.
        string bearerSelectionMode = default("legacy"); // legacy or adaptive
        string bearerUtilityMetric = default("delay"); // delay or energy
        double bearerSwitchMargin = default(0);
        double bearerEnergyFloor @unit(J) = default(1e-9J);
        double udpDeliveryProbability = default(-1);
        double udpEstimatedDelay @unit(s) = default(-1s);
        double udpAttemptEnergy @unit(J) = default(-1J);
        double terDeliveryProbability = default(-1);
        double terEstimatedDelay @unit(s) = default(-1s);
        double terAttemptEnergy @unit(J) = default(-1J);
        int shoreStationId;
        string vdeAvailability = default("");
        bool preferVde = default(true);
        @class(MarineMultiBearerGateway);
        @signal[vdeSubmitted](type=long);
        @signal[vdeCompletedSuccess](type=long);
        @signal[vdeCompletedFailure](type=long);
        @signal[vdeCompletionResult](type=long);
        @signal[vdeStaleIndication](type=long);
        @signal[bearerHandoff](type=inet::MarineBearerEvent);
        @signal[bearerCompletion](type=inet::MarineBearerEvent);
    gates:
        input vdeSocketIn;
        output vdeSocketOut;
}
