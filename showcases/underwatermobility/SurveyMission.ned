// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwatermobility;

import inet.mobility.single.BonnMotionMobility;

// Replays a survey vehicle's BonnMotion track without a communication stack so the
// trajectory can be inspected independently.
//
network SurveyMission
{
    parameters:
        @display("bgb=360,220,#bfe3f6");
        @figure[waterDeep](type=rectangle; pos=0,115; size=360,105; fillColor=#8ac5e6; lineOpacity=0; zIndex=-3);
    submodules:
        survey: BonnMotionMobility {
            @display("i=maritime/auv;p=50,50");
        }
}
