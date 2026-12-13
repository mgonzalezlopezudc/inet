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
        @display("bgb=350,200");
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,140");
        }
        radioMedium: OpticalRadioMedium {
            @display("p=220,140");
        }
        surveyor: StandardHost {
            @display("p=10,20;i=maritime/auv");
        }
        logger: StandardHost {
            @display("p=20,20;i=maritime/sensor");
        }
}
