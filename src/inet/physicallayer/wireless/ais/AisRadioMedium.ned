// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.ais;

import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;

// Provides a shared scalar medium for AIS stations. The default cache duration covers a
// five-slot AIS transmission. Use a VDES medium when the network also models other VHF
// services.
//
module AisRadioMedium extends ScalarRadioMedium
{
    parameters:
        listeningFilter = true;
        radioModeFilter = true;
        sameTransmissionStartTimeCheck = "ignore";
        analogModel.ignorePartialInterference = true;
        backgroundNoise.power = default(-117dBm);
        mediumLimitCache.maxTransmissionDuration = default(134ms); // Five AIS slots at 9600 bit/s.
        mediumLimitCache.minInterferenceTime = 0s;
        @display("i=maritime/vhf_medium");
}
