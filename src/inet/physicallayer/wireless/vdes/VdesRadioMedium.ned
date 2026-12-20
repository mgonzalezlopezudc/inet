// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;

// Provides a shared VHF medium for AIS, ASM and VDE. It recognizes radios belonging to
// the same equipment so local transmission conflicts can be handled by the station
// coordinator.
//
module VdesRadioMedium extends ScalarRadioMedium
{
    parameters:
        @class(VdesRadioMedium);
        listeningFilter = true;
        radioModeFilter = true;
        sameTransmissionStartTimeCheck = "ignore";
        analogModel.ignorePartialInterference = true;
        backgroundNoise.typename = default("VdesBandNoise");
        mediumLimitCache.maxTransmissionDuration = default(134ms);
        mediumLimitCache.minInterferenceTime = 0s;
        @display("i=maritime/vhf_medium");
}
