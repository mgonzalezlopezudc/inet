// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwatermobility;

import inet.mobility.single.BonnMotionMobility;

network SurveyMission
{
    parameters:
        @display("bgb=300,180");
    submodules:
        survey: BonnMotionMobility {
            @display("i=misc/sensor;p=50,50");
        }
}
