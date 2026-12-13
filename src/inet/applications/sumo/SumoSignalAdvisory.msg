//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.applications.base.ApplicationPacket;

namespace inet;

//
// Application packet carrying a SUMO traffic light state snapshot and phase-switch time.
//
// Broadcast by ~SumoSignalAdvisorySender and evaluated by
// ~SumoSignalAdvisoryReceiver to determine whether an approaching vehicle can
// clear an active green phase before the next signal transition.
//
// @see ~ApplicationPacket, ~SumoSignalAdvisorySender, ~SumoSignalAdvisoryReceiver
//
class SumoSignalAdvisory extends ApplicationPacket
{
    string controllerId; // SUMO traffic light controller identifier
    string state; // SUMO red-yellow-green signal state string indexed by connection linkIndex
    simtime_t sampleTime; // OMNeT++ simulation time of the SUMO snapshot from which this advisory was read
    simtime_t nextSwitch; // Simulation time of the controller's next scheduled phase switch
}
