// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.maritimegateway;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.EthernetLink;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// An underwater sensor sends observations to a buoy, which forwards them
// over Ethernet to shore using a separate UDP socket.
network AcousticToWired
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        sensor: StandardHost {
            @display("i=maritime/sensor");
        }
        buoy: StandardHost {
            @display("i=maritime/buoy");
        }
        shore: StandardHost {
            @display("i=maritime/shore");
        }
    connections:
        buoy.ethg++ <--> EthernetLink { datarate = 100Mbps; } <--> shore.ethg++;
}
