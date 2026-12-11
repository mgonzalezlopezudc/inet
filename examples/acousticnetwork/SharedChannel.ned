// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acousticnetwork;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network SharedChannel
{
    submodules:
        radioMedium: AcousticRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        sensorA: StandardHost {
            @display("p=120,100;i=misc/sensor");
        }
        sensorB: StandardHost {
            @display("p=120,300;i=misc/sensor");
        }
        sink: StandardHost {
            @display("p=400,200;i=misc/sensor");
        }
}
