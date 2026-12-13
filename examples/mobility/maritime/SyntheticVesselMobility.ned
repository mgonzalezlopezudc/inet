//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.mobility.maritime;

import inet.mobility.single.GnssTrackMobility;

// Records the three scene coordinates of a vessel following a GNSS track for comparison
// with the input trajectory.
//
simple SyntheticVesselMobility extends GnssTrackMobility
{
    parameters:
        @statistic[positionX](source=xCoord(mobilityPos(mobilityStateChanged)); record=last,mean,vector?; unit=m); // Scene x coordinate in metres along the replayed track.
        @statistic[positionY](source=yCoord(mobilityPos(mobilityStateChanged)); record=last,mean,vector?; unit=m); // Scene y coordinate in metres along the replayed track.
        @statistic[positionZ](source=zCoord(mobilityPos(mobilityStateChanged)); record=last,mean,vector?; unit=m); // Scene altitude in metres along the replayed track.
}
