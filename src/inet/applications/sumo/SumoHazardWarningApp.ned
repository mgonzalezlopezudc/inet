//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.sumo;

import inet.applications.udpapp.UdpSink;

//
// UDP sink application that receives hazard warnings and requests a reduced vehicle speed.
//
// Extends ~UdpSink to listen for incoming warning packets on `localPort`. When
// `respondToWarning` is true, each received packet instructs the bound
// ~SumoMobility module to request `warningSpeed` at the next SUMO step boundary.
//
// @see ~UdpSink, ~SumoMobility, ~SumoSignalAdvisoryReceiver
//
simple SumoHazardWarningApp extends UdpSink
{
    parameters:
        string mobilityModule = default("^.mobility"); // Module path of the local vehicle's ~SumoMobility submodule
        bool respondToWarning = default(true); // Whether receiving a warning packet triggers a SUMO speed request
        double warningSpeed @unit(mps); // Target vehicle speed requested from SUMO when a warning is received
        @class(SumoHazardWarningApp);
}
