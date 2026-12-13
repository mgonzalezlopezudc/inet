// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.acousticenergy;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Two stationary acoustic hosts with synthetic electrical power consumption.
network AcousticEnergy
{
    submodules:
        radioMedium: AcousticRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        sensor: StandardHost {
            @display("p=140,180;i=maritime/sensor");
        }
        buoy: StandardHost {
            @display("p=400,180;i=maritime/buoy");
        }
}
