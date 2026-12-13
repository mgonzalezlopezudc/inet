//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.sumo;

import inet.applications.udpapp.UdpBasicApp;

//
// Roadside UDP application that periodically broadcasts ~SumoSignalAdvisory messages for one traffic light.
//
// Extends ~UdpBasicApp and replaces its payload generation to sample the live
// signal state string and next phase-switch time of `controllerId` from
// ~SumoScenarioManager (which must include `controllerId` in `trafficLightIds`
// and set `observeTrafficLightTiming = true`). Each send event emits a
// ~SumoSignalAdvisory packet whenever both the state and switch time are
// available in the current snapshot.
//
// @see ~UdpBasicApp, ~SumoSignalAdvisory, ~SumoSignalAdvisoryReceiver, ~SumoScenarioManager
//
simple SumoSignalAdvisorySender extends UdpBasicApp
{
    parameters:
        string sumoManagerModule; // Module path of the coordinating ~SumoScenarioManager
        string controllerId; // SUMO traffic light controller ID to sample and broadcast (must appear in `trafficLightIds`)
        @class(SumoSignalAdvisorySender);
}
