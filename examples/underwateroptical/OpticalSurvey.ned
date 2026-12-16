// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.underwateroptical;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.opticalradio.OpticalRadioMedium;

// Connects a surveyor and logger through water using an optical medium. Their separation
// and orientation determine whether the beam reaches the receiver.
//
network OpticalSurvey
{
    parameters:
        @display("bgb=580,320");
        @figure[sky](type=rectangle; pos=0,0; size=580,60; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,60; size=580,145; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterLower](type=rectangle; pos=0,205; size=580,115; fillColor=#84c0e3; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,60,580,60; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        *.mobility.updateDisplayString = false;
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,30;is=s");
        }
        radioMedium: OpticalRadioMedium {
            @display("p=395,30;is=s");
        }
        surveyor: StandardHost {
            @display("p=155,132;i=maritime/auv");
        }
        logger: StandardHost {
            @display("p=385,232;i=maritime/sensor");
        }
}
