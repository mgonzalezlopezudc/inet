// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticmobilereplay;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.common.contract.packetlevel.IRadioMedium;

// Replays the acoustic link between a moving surveyor and a logger using endpoint tracks
// and path snapshots from the same dataset.
//
network MobileChannelReplay
{
    parameters:
        @display("bgb=560,300");
        @figure[sky](type=rectangle; pos=0,0; size=560,64; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,64; size=560,126; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,190; size=560,110; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,64,560,64; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[surfaceLabel](type=text; pos=14,70; text="Mobile acoustic replay"; color=#103550; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,32;is=s");
        }
        radioMedium: <> like IRadioMedium {
            @display("p=485,32;is=s");
        }
        surveyor: StandardHost {
            @display("p=165,140;i=maritime/auv");
        }
        logger: StandardHost {
            @display("p=395,225;i=maritime/sensor");
        }
}
