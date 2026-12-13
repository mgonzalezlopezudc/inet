// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acousticnetwork;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Sends traffic from a sensor to a sink over a single acoustic link. Use this topology to
// isolate propagation and packet timing.
//
network PointToPoint
{
    submodules:
        radioMedium: AcousticRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        sensor: StandardHost {
            @display("p=150,200;i=maritime/sensor");
        }
        sink: StandardHost {
            @display("p=400,200;i=maritime/buoy");
        }
}
