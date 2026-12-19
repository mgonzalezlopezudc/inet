// SPDX-License-Identifier: LGPL-3.0-or-later

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Vary the number of acoustic sensors sharing one channel with a common buoy.
network SensorFleet
{
    parameters:
        int numSensors;
    submodules:
        radioMedium: AcousticRadioMedium;
        configurator: Ipv4NetworkConfigurator;
        sensor[numSensors]: StandardHost;
        buoy: StandardHost;
}
