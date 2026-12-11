// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acousticnetwork;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.Router;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network StaticRelay
{
    submodules:
        firstMedium: AcousticRadioMedium;
        secondMedium: AcousticRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        sensor: StandardHost {
            @display("p=100,200;i=misc/sensor");
        }
        relay: Router {
            @display("p=300,200");
        }
        sink: StandardHost {
            @display("p=500,200;i=misc/sensor");
        }
}
