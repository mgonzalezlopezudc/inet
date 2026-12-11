// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acousticnetwork;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network PointToPoint
{
    submodules:
        radioMedium: AcousticRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        sensor: StandardHost {
            @display("p=150,200;i=misc/sensor");
        }
        sink: StandardHost {
            @display("p=400,200;i=misc/sensor");
        }
}
