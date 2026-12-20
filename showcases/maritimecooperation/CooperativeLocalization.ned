// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimecooperation;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeLocalization
{
    @display("bgb=560,320");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=60,40;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=490,40;is=s");
        }
        anchor[4]: StandardHost {
            @display("p=100,100,r,4,115;i=maritime/anchor");
        }
        vehicle: StandardHost {
            @display("p=280,250;i=maritime/auv");
        }
}
