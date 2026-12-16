// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegateway;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Places a sensor and survey host on the same acoustic medium to study collection along a
// survey trajectory.
//
network SurveyCollection
{
    parameters:
        @display("bgb=520,280");
        @figure[sky](type=rectangle; pos=0,0; size=520,60; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,60; size=520,115; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,175; size=520,105; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,60,520,60; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        *.mobility.updateDisplayString = false;
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,30;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=445,30;is=s");
        }
        sensor: StandardHost {
            @display("p=360,220;i=maritime/sensor");
        }
        survey: StandardHost {
            @display("p=150,130;i=maritime/auv");
        }
}
