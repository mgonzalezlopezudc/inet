// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimedtnvde;

// Scores UDP, terrestrial VDE, allocated satellite VDE and local BPv7 admission
// for the same queued record. Connect a dedicated SAT service and the local
// bundle agent. In adaptive mode specify estimates for all four paths. A SAT
// acknowledgement or a bundle admission is distinct from final shore delivery.
//
simple MarineUnifiedMultiBearerGateway extends MarineDtnMultiBearerGateway
{
    parameters:
        exactRecordSelection = default(true);
        bool maximizeFreshnessGain = default(false); // Prefer the greatest advance in source generation time since local handoff. Requires udpOldestFirstInterval >= 2.
        int maxFreshnessSources = default(1024); // Maximum distinct sources per gateway start when tracking generation time.
        int satDestinationId; // Destination station identifier for satellite transfers.
        int maxSatRecordBytes @unit(B) = default(217B); // Maximum serialized record size for the satellite path, including the header.
        int satHistoryCapacity = default(16); // Number of satellite record identities tracked for duplicate handling.
        string satAvailability; // Sorted half-open local contact windows.
        double satDeliveryProbability = default(-1); // Configured probability of final receipt after a SAT handoff.
        double satEstimatedDelay @unit(s) = default(-1s); // Configured end-to-end delay for prediction.
        double satAttemptEnergy @unit(J) = default(-1J); // Configured incremental energy per attempt.
        @class(MarineUnifiedMultiBearerGateway);
        @signal[satSubmitted](type=long); // Observations submitted for allocated satellite delivery.
        @signal[satCompletionResult](type=long); // Service result code returned for a satellite request.
    gates:
        input satSocketIn; // Binding results, completions and data from satellite VDE.
        output satSocketOut; // Requests to the satellite VDE service.
}
