// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.maritime.MarineObservationGateway;

// Shares a paced observation queue between UDP and acknowledged terrestrial VDE. Set an
// explicit egressIpv4Mtu. Adaptive selection and deadline ordering require
// exactRecordSelection. In adaptive mode configure probability, delay and energy for
// both bearers.
//
simple MarineMultiBearerGateway extends MarineObservationGateway
{
    parameters:
        udpOldestFirstInterval = default(0);
        bool exactRecordSelection = default(false); // Select one queue record before scoring its bearers.
        string bearerSelectionMode = default("legacy"); // legacy or adaptive
        string bearerUtilityMetric = default("delay"); // delay or energy
        string feedbackSinks = default(""); // Space-separated observation sink paths for ideal feedback. Mutually exclusive with feedbackPort.
        bool diversifyCopies = default(false); // Prefer another feasible bearer for a second identical copy while awaiting confirmation.
        int feedbackPort = default(0); // Accept UDP receipts from this port at destAddress on the gateway output socket. Zero disables transmitted feedback.
        double feedbackTimeout @unit(s) = default(30s); // Only receipts strictly before this elapsed time count as timely.
        double feedbackWeight = default(0.5); // Weight of the newest observation in the exponential average.
        double feedbackActivePower @unit(W) = default(0W); // Optional cost per second waiting for confirmation. Zero preserves configured energy costs.
        int feedbackCapacity = default(1024); // Maximum number of live observation identities, including duplicate guards.
        double bearerSwitchMargin = default(0); // Fractional utility improvement required to switch away from an eligible previous bearer.
        double bearerEnergyFloor @unit(J) = default(1e-9J); // Positive lower bound on the energy divisor in adaptive scoring.
        double udpDeliveryProbability = default(-1); // Estimated UDP delivery probability from 0 to 1 in adaptive mode. Leave at -1 otherwise.
        double udpEstimatedDelay @unit(s) = default(-1s); // Predicted UDP delivery delay used for deadline checks and delay scoring.
        double udpAttemptEnergy @unit(J) = default(-1J); // Estimated energy per UDP attempt for adaptive selection.
        double terDeliveryProbability = default(-1); // Estimated terrestrial VDE delivery probability from 0 to 1 in adaptive mode. Leave at -1 otherwise.
        double terEstimatedDelay @unit(s) = default(-1s); // Predicted terrestrial VDE delivery delay used for deadline checks and delay scoring.
        double terAttemptEnergy @unit(J) = default(-1J); // Estimated energy per terrestrial VDE attempt for adaptive selection.
        int shoreStationId; // Address of the shore station receiving terrestrial VDE requests.
        string vdeAvailability = default(""); // Space-separated start and end times for terrestrial service. Each end is exclusive.
        bool preferVde = default(true); // Give terrestrial VDE priority over UDP when both are eligible in legacy mode.
        @class(MarineMultiBearerGateway);
        @signal[vdeSubmitted](type=long); // Observations submitted for acknowledged terrestrial VDE transfer.
        @signal[vdeCompletedSuccess](type=long); // Terrestrial requests completed successfully by the VDE service.
        @signal[vdeCompletedFailure](type=long); // Terrestrial requests ending in a service failure.
        @signal[vdeCompletionResult](type=long); // VDE service result code for a completed terrestrial request.
        @signal[vdeStaleIndication](type=long); // Indications that no longer match the gateway's active service state.
        @signal[bearerHandoff](type=inet::MarineBearerEvent); // Borrowed event identifying the selected transport and the observation submitted.
        @signal[bearerCompletion](type=inet::MarineBearerEvent); // Borrowed event pairing the terminal service result with the original observation.
    gates:
        input vdeSocketIn; // Binding results, completions and data from terrestrial VDE.
        output vdeSocketOut; // Service requests to the terrestrial VDE MAC.
}
