// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

// Adds allocated satellite VDE as a fallback or a candidate in adaptive selection.
// Set a positive maxRecordAge and supply satellite contact windows. A handoff
// must fit the satellite record size limit, including the observation header.
//
simple MarineSatMultiBearerGateway extends MarineMultiBearerGateway
{
    parameters:
        int satDestinationId; // Destination station identifier for satellite transfers.
        int maxSatRecordBytes @unit(B) = default(217B); // Maximum serialized record size for the satellite path, including the header.
        int satHistoryCapacity = default(16); // Number of satellite record identities tracked for duplicate handling.
        string satAvailability; // Sorted half-open local contact windows.
        double satDeliveryProbability = default(-1); // Configured probability of final receipt after a SAT handoff.
        double satEstimatedDelay @unit(s) = default(-1s); // Configured end-to-end delay for prediction.
        double satAttemptEnergy @unit(J) = default(-1J); // Configured incremental energy per attempt.
        @class(MarineSatMultiBearerGateway);
        @signal[satSubmitted](type=long); // Observations submitted for allocated satellite delivery.
        @signal[satCompletionResult](type=long); // Service result code returned for a satellite request.
    gates:
        input satSocketIn; // Binding results, completions and data from satellite VDE.
        output satSocketOut; // Requests to the satellite VDE service.
}
