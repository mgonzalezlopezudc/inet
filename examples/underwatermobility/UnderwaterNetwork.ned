// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.underwatermobility;

import inet.node.inet.StandardHost;

// Synthetic local scene with a fixed sensor, a surface buoy, and a survey
// track. The path is drawn offline so canvas redraws do not sample mobility.
network UnderwaterNetwork
{
    parameters:
        @display("bgb=300,300");
        @figure[chart](type=image; image="maps/underwatersynthetic"; pos=0,0; size=300,300; anchor=nw; zIndex=-2);
        @figure[path](type=polyline; points=50,50,150,100,250,150; lineColor=orange; lineWidth=3; zIndex=-1);
        @figure[depth](type=label; pos=8,280; text="Survey depth 20–30 m"; anchor=sw; color=black);
    submodules:
        buoy: StandardHost {
            @display("p=150,150;i=maritime/buoy");
        }
        sensor: StandardHost {
            @display("p=250,250;i=maritime/sensor");
        }
        survey: StandardHost {
            @display("p=50,50;i=maritime/auv");
        }
}
