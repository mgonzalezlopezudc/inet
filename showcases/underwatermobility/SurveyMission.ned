// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwatermobility;

import inet.mobility.single.BonnMotionMobility;

// Replays a survey vehicle's BonnMotion track without a communication stack so the
// trajectory can be inspected independently.
//
network SurveyMission
{
    parameters:
        @display("bgb=300,180");
    submodules:
        survey: BonnMotionMobility {
            @display("i=maritime/auv;p=50,50");
        }
}
