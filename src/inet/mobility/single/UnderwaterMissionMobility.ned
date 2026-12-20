// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.mobility.single;

import inet.mobility.base.MobilityBase;

// Runs one prevalidated approach, sampling dwell and departure. The three
// legs use configured endpoints in the same local Cartesian frame.
simple UnderwaterMissionMobility extends MobilityBase
{
    parameters:
        object startPosition; // [x,y,z] in metres
        object samplePosition; // Dwell waypoint in the same frame
        object completedPosition; // Endpoint if sampling completes
        object timedOutPosition; // Endpoint if the dwell times out
        double approachDuration @unit(s); // Travel time from the initial position to the sampling point.
        double dwellDuration @unit(s); // Time budget at the sampling point.
        double completedLegDuration @unit(s); // Travel time along the departure leg after successful completion.
        double timedOutLegDuration @unit(s); // Travel time along the departure leg after timeout.
        @class(UnderwaterMissionMobility);
        @lifecycleSupport;
        @signal[underwaterMissionPhaseChanged](type=long); // UnderwaterMissionPhase
        @signal[sampleRequested](type=long); // Request ID, local to this module
        @display("i=maritime/mission_path");

    gates:
        input sampleCompletedIn @directIn; // UnderwaterSampleCompletion
}
