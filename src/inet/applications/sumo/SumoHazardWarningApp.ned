//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.sumo;

import inet.applications.udpapp.UdpSink;

// Receives hazard warnings on a dedicated UDP port and requests a lower traffic speed.
simple SumoHazardWarningApp extends UdpSink
{
    parameters:
        string mobilityModule = default("^.mobility");
        bool respondToWarning = default(true);
        double warningSpeed @unit(mps);
        @class(SumoHazardWarningApp);
}
