// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegateway;

import inet.mobility.single.BonnMotionMobility;

// Replays the survey track in the chart's scene coordinates.
//
simple ChartedSurveyMobility extends BonnMotionMobility
{
    parameters:
        @statistic[positionX](source=xCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear); // Scene x coordinate in metres along the replayed track.
        @statistic[positionY](source=yCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear); // Scene y coordinate in metres along the replayed track.
        @statistic[positionZ](source=zCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear); // Scene altitude in metres along the replayed track.
}
