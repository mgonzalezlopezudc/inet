// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acousticnetwork;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Places two transmitting sensors and a common sink on one acoustic medium so their
// transmissions can overlap at the receiver.
//
network SharedChannel
{
    parameters:
        @display("bgb=620,360");
        @figure[sky](type=rectangle; pos=0,0; size=620,88; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,88; size=620,122; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterLower](type=rectangle; pos=0,210; size=620,115; fillColor=#8ac5e6; lineOpacity=0; zIndex=-3);
        @figure[seabed](type=rectangle; pos=0,325; size=620,35; fillColor=#5c9ec7; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,88,620,88; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[surfaceLabel](type=text; pos=14,94; text="Sea surface (Z = 0 m)"; color=#103550; zIndex=-1);
        @figure[seabedLabel](type=text; pos=14,334; text="Seabed (Z = -150 m)"; color=#ffffff; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        radioMedium: AcousticRadioMedium {
            @display("p=545,44;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,44;is=s");
        }
        sensorA: StandardHost {
            @display("p=130,295;i=maritime/sensor");
        }
        sensorB: StandardHost {
            @display("p=490,295;i=maritime/sensor");
        }
        sink: StandardHost {
            @display("p=310,88;i=maritime/buoy");
        }
}
