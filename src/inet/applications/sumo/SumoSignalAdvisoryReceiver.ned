//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.sumo;

import inet.applications.udpapp.UdpSink;

//
// Vehicle UDP sink application that acts on ~SumoSignalAdvisory messages for an upcoming green phase.
//
// Extends ~UdpSink and coordinates with ~SumoMobility (requiring
// `observeVehicleLanes = true` and `observeTrafficLightTiming = true` on
// ~SumoScenarioManager). When `respondToAdvisory` is true and no override timer
// is active, an incoming ~SumoSignalAdvisory triggers a temporary speed request
// at `advisorySpeed` if the advisory is within `maximumAge`, `nextSwitch` is in
// the future, the vehicle's upcoming signal matches `controllerId` with priority
// green (`'G'`), and the remaining stop-line distance can be cleared before
// `nextSwitch` at `advisorySpeed`. Speed control is released back to SUMO after
// `holdTime` or when the node stops or crashes.
//
// @see ~UdpSink, ~SumoSignalAdvisory, ~SumoSignalAdvisorySender, ~SumoMobility
//
simple SumoSignalAdvisoryReceiver extends UdpSink
{
    parameters:
        string mobilityModule = default("^.mobility"); // Module path of the local vehicle's ~SumoMobility submodule
        bool respondToAdvisory = default(true); // Whether qualifying signal advisories trigger a temporary speed override
        double advisorySpeed @unit(mps); // Positive target speed requested when the vehicle can clear the green phase in time
        double maximumAge @unit(s); // Nonnegative maximum allowed age of an incoming advisory relative to simulation time
        double holdTime @unit(s); // Positive duration for which `advisorySpeed` is held before releasing speed control to SUMO
        @class(SumoSignalAdvisoryReceiver);
}
