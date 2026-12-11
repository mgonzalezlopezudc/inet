// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegateway;

import inet.mobility.single.BonnMotionMobility;

simple ChartedSurveyMobility extends BonnMotionMobility
{
    parameters:
        @statistic[positionX](source=xCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear);
        @statistic[positionY](source=yCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear);
        @statistic[positionZ](source=zCoord(mobilityPos(mobilityStateChanged)); record=vector; unit=m; interpolationmode=linear);
}
