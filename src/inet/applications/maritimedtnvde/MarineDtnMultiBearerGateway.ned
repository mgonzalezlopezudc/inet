// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimedtnvde;

import inet.applications.maritimevde.MarineMultiBearerGateway;

// Adds bundle submission to the UDP and terrestrial VDE gateway. A record must fit the
// bundle payload limit and have enough time left for a valid bundle lifetime. A handoff
// precedes the agent's admission result. Count delivery at the remote sink. Set a
// positive maxRecordAge and an explicit egressIpv4Mtu. Supports legacy preference,
// exactRecordSelection, and adaptive bearer selection.
//
simple MarineDtnMultiBearerGateway extends MarineMultiBearerGateway
{
    parameters:
        string dtnProducerId; // Local producer identity on bundle submission requests.
        string dtnDestination; // Destination service endpoint identifier of the remote bundle sink.
        string dtnAvailability = default(""); // Space-separated start and end times for local submission windows. Empty permits continuous service.
        bool preferDtn = default(true); // Give eligible DTN handoff priority over both original bearers in legacy or static exact modes.
        int maxDtnAduBytes @unit(B) = default(1449B); // Complete serialized observation, including its header.
        double dtnDeliveryProbability = default(-1); // Configured DTN end-to-end delivery probability in adaptive mode.
        double dtnEstimatedDelay @unit(s) = default(-1s); // Configured DTN end-to-end delay estimate in adaptive mode.
        double dtnAttemptEnergy @unit(J) = default(-1J); // Configured DTN per-attempt energy estimate in adaptive mode.
        @class(MarineDtnMultiBearerGateway);
        @signal[dtnHandoff](type=inet::Packet); // Observation submitted to the local bundle agent, before admission is known.
        @signal[dtnAdmitted](type=long); // Requests accepted into the local bundle service.
        @signal[dtnRejected](type=long); // Requests refused by the local bundle service.
        @signal[dtnUnknown](type=long); // Outstanding requests whose outcome became unknown on a crash.
    gates:
        output dtnRequestOut; // Submit an observation to the local bundle agent with zero propagation delay.
        input dtnResultIn; // Admission result for the outstanding bundle request.
}
