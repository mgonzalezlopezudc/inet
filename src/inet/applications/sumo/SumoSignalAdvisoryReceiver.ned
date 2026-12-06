//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.sumo;

import inet.applications.udpapp.UdpSink;

// Requests a temporary speed override after receiving a timely advisory for the current movement.
simple SumoSignalAdvisoryReceiver extends UdpSink
{
    parameters:
        string mobilityModule = default("^.mobility");
        bool respondToAdvisory = default(true);
        double advisorySpeed @unit(mps);
        double maximumAge @unit(s);
        double holdTime @unit(s);
        @class(SumoSignalAdvisoryReceiver);
}
