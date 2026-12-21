// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwater;

import inet.applications.udpapp.UdpBasicApp;

// Probe optical, then optionally induction, then fall back to acoustic.
// destAddresses lists optical, acoustic and optionally induction in that order.
// Use an offer interval longer than the sum of the probe timeouts.
simple UnderwaterProbeApp extends UdpBasicApp
{
    parameters:
        int probePort; // Optical echo service port
        double probeTimeout @unit(s); // Exclusive deadline in simulation time
        double inductionProbeTimeout @unit(s) = default(0s); // Positive if the third destination is configured.
        @class(UnderwaterProbeApp);
        @signal[opticalSelected](type=bool);
        @statistic[opticalSelected](source=opticalSelected; record=vector);
        @signal[bearerSelected](type=long);
        @statistic[bearerSelected](source=bearerSelected; record=vector);
        @display("i=maritime/telemetry_source");
}
