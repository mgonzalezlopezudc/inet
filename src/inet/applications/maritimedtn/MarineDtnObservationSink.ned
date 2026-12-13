// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimedtn;

import inet.applications.maritime.MarineObservationSink;

// Registers an observation endpoint with the local bundle protocol agent.
// The sink checks the original observation age again at delivery. A record
// reaching its deadline is already expired, even if its bundle was accepted.
//
simple MarineDtnObservationSink extends MarineObservationSink
{
    parameters:
        string serviceEid; // Endpoint identifier registered with the local bundle agent.
        double maxRecordAge @unit(s); // Age limit measured from the original record creation time.
        localPort = default(0); // This sink binds to a bundle service instead of UDP.
        @class(MarineDtnObservationSink);
        @signal[expiredAtDestination](type=long); // Records arriving at or after their application deadline.
        @signal[invalidDestinationExpiry](type=long); // Adding maxRecordAge to the creation time would overflow simulation time.
    gates:
        input bundleIn; // Deliveries to the registered observation endpoint.
        output registrationOut; // Register the receiving service with the bundle agent.
}
