// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.maritime.MarineObservationGateway;

// Shares the observation FIFO and pace between UDP and acknowledged TER.
simple MarineMultiBearerGateway extends MarineObservationGateway
{
    parameters:
        udpOldestFirstInterval = default(0);
        bool exactRecordSelection = default(false); // Select one queue record before scoring its bearers.
        int shoreStationId;
        string vdeAvailability = default("");
        bool preferVde = default(true);
        @class(MarineMultiBearerGateway);
        @signal[vdeSubmitted](type=long);
        @signal[vdeCompletedSuccess](type=long);
        @signal[vdeCompletedFailure](type=long);
        @signal[vdeCompletionResult](type=long);
        @signal[vdeStaleIndication](type=long);
    gates:
        input vdeSocketIn;
        output vdeSocketOut;
}
