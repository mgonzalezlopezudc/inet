// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimedtn;

import inet.applications.maritime.MarineObservationSink;

// Accepts clock-bound observation records at a local registered BPA service.
simple MarineDtnObservationSink extends MarineObservationSink
{
    parameters:
        string serviceEid;
        double maxRecordAge @unit(s);
        localPort = default(0); // This sink binds to a bundle service instead of UDP.
        @class(MarineDtnObservationSink);
        @signal[expiredAtDestination](type=long);
        @signal[invalidDestinationExpiry](type=long);
    gates:
        input bundleIn;
        output registrationOut;
}
