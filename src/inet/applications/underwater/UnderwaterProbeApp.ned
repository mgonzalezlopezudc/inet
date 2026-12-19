// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwater;

import inet.applications.udpapp.UdpBasicApp;

// Send one probe per offer to a UdpEchoApp on the optical subnet.
// destAddresses lists the optical and acoustic addresses in that order.
// Use a send interval longer than probeTimeout. Stopping cancels a pending offer.
simple UnderwaterProbeApp extends UdpBasicApp
{
    parameters:
        int probePort; // Optical echo service port
        double probeTimeout @unit(s); // Exclusive deadline in simulation time
        @class(UnderwaterProbeApp);
        @signal[opticalSelected](type=bool);
        @statistic[opticalSelected](source=opticalSelected; record=vector);
}
