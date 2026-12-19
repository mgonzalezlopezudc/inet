// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.automotive.platform;

import inet.physicallayer.wireless.noise.NoiseSource;

// A stationary source of intermittent co-channel interference beside the road.
network WirelessBraking extends VehiclePlatform
{
    submodules:
        interference: NoiseSource {
            mobility.initFromDisplayString = false;
            mobility.initialX = 32m;
            mobility.initialY = 22m;
            mobility.initialZ = 0m;
            transmitter.signalAnalogRepresentation = "scalar";
            transmitter.centerFrequency = 5900MHz;
            transmitter.bandwidth = 10MHz;
        }
}
