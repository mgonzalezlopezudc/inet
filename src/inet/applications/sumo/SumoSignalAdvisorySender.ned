//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.sumo;

import inet.applications.udpapp.UdpBasicApp;

// Broadcasts the most recent SUMO state and phase timing for one controller.
simple SumoSignalAdvisorySender extends UdpBasicApp
{
    parameters:
        string sumoManagerModule;
        string controllerId;
        @class(SumoSignalAdvisorySender);
}
