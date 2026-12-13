// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

// Adds allocated SAT as a fallback or as a candidate in adaptive selection.
simple MarineSatMultiBearerGateway extends MarineMultiBearerGateway
{
    parameters:
        int satDestinationId;
        int maxSatRecordBytes @unit(B) = default(217B);
        int satHistoryCapacity = default(16);
        string satAvailability; // Sorted half-open local contact windows.
        double satDeliveryProbability = default(-1); // Configured probability of final receipt after a SAT handoff.
        double satEstimatedDelay @unit(s) = default(-1s); // Configured end-to-end delay for prediction.
        double satAttemptEnergy @unit(J) = default(-1J); // Configured incremental energy per attempt.
        @class(MarineSatMultiBearerGateway);
        @signal[satSubmitted](type=long);
        @signal[satCompletionResult](type=long);
    gates:
        input satSocketIn;
        output satSocketOut;
}
