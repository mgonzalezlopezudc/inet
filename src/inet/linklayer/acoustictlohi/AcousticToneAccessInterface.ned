// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustictlohi;

import inet.linklayer.acoustic.AcousticInterface;
import inet.physicallayer.wireless.acoustictone.AcousticTonePort;

// Peers use an ideal common epoch and one 105 ms contention phase per data slot.
// Configure one-way delay in [10ms, 100ms] and verify symmetric tone detectability.
module AcousticToneAccessInterface extends AcousticInterface
{
    parameters:
        centerFrequency = default(25000Hz);
        bandwidth = default(2000Hz);
        mac.typename = default("AcousticToneAccessMac");
        mac.mtu = default(77B);
        radio.initialRadioMode = "receiver";
    submodules:
        tone: AcousticTonePort {
            mobilityModule = "^.^.^.^.mobility";
            radioMediumModule = "^.^.^.^.radioMedium";
            dataRadioModule = "^.^.radio";
            resultModule = "^.^.mac";
            energySourceModule = absPath(parent.energySourceModule);
            @display("p=450,250;i=block/wrxtx");
        }
}
