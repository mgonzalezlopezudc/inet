// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.showcases.janus.battery;

import inet.examples.janus.JanusNetwork;
import inet.power.storage.SimpleEpEnergyStorage;
import inet.power.consumer.SignalEpEnergyConsumer;

// The detector and decoder share one dedicated battery. The transmitting
// station has its own supply and the receiver radio represents the detector.
network JanusBattery extends JanusNetwork
{
    submodules:
        energyStorage: SimpleEpEnergyStorage;
        decoder: SignalEpEnergyConsumer {
            deviceModule = "^.node[1].mac";
            powerSignal = "decoderPower";
            initialPower = 0W; // JanusMac announces the detector load during initialization.
        }
}
