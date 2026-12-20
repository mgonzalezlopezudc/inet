// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.visualizer.canvas.maritime;

import inet.mobility.contract.IMobility;
import inet.visualizer.canvas.scene.MaritimeCanvasVisualizer;

module SurveyContact
{
    @display("bgb=240,180;i=maritime/cargo");
    submodules:
        mobility: <default("inet.mobility.static.StationaryMobility")> like IMobility {
            @display("p=120,90;is=s");
        }
}

network MaritimeSurvey
{
    @display("bgb=1100,740,#040c1a");
    submodules:
        visualizer: MaritimeCanvasVisualizer {
            @display("p=550,100");
        }
        vessel[1]: SurveyContact {
            @display("p=400,200");
        }
        buoy[1]: SurveyContact {
            @display("p=750,240");
        }
        vehicle[1]: SurveyContact {
            @display("p=350,350");
        }
        sensor[3]: SurveyContact {
            @display("p=250,520,row,300");
        }
}
