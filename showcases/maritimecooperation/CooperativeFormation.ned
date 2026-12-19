// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimecooperation;

import inet.applications.underwatercooperation.CooperativePositionProbe;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeFormation
{
    @display("bgb=560,320");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=60,40;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=490,40;is=s");
        }
        leader: StandardHost {
            @display("p=400,160;i=maritime/auv");
        }
        follower[2]: StandardHost {
            @display("p=200,100,c,110;i=maritime/auv");
        }
        probe[2]: CooperativePositionProbe {
            firstMobility = "^.leader.mobility";
            secondMobility = "^.follower[" + string(index) + "].mobility";
            @display("p=200,50,r,2,100");
        }
}
