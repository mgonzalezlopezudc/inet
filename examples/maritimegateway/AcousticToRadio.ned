// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.maritimegateway;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.common.medium.UnitDiskRadioMedium;

// The buoy has separate acoustic and surface radio interfaces. The surface
// medium uses an idealized range model and is independent of the acoustic medium.
network AcousticToRadio
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        surfaceMedium: UnitDiskRadioMedium;
        sensor: StandardHost {
            @display("i=maritime/sensor");
        }
        buoy: StandardHost {
            @display("i=maritime/buoy");
        }
        shore: StandardHost {
            @display("i=maritime/shore");
        }
}
