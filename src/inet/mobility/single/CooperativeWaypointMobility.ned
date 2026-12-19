// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.mobility.single;

import inet.mobility.base.MobilityBase;

// Piecewise linear movement towards runtime waypoints, with a bounded speed.
simple CooperativeWaypointMobility extends MobilityBase
{
    parameters:
        object startPosition; // Cartesian [x,y,z] in metres.
        double speed @unit(mps);
        @class(CooperativeWaypointMobility);
        @signal[waypointReached](type=long);
        @statistic[waypointReached](source=waypointReached; record=count,vector);
}
