// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.opticalradio;

import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;
import inet.physicallayer.wireless.optical.OpticalPathLoss;
import inet.physicallayer.wireless.optical.OpticalPropagation;

// Combines constant-speed propagation through water and directional optical path loss.
// The default model omits background noise and obstacle loss. Use OpticalRadio for the
// participating endpoints.
//
module OpticalRadioMedium extends ScalarRadioMedium
{
    parameters:
        propagation.typename = "OpticalPropagation";
        pathLoss.typename = "OpticalPathLoss";
        backgroundNoise.typename = "";
        obstacleLoss.typename = "";
        mediumLimitCache.minInterferenceTime = 0s;
        mediumLimitCache.maxInterferenceRange = nan m;
        rangeFilter = "";
        listeningFilter = false;
        macAddressFilter = false;
        sameTransmissionStartTimeCheck = "ignore";
        @signal[opticalReceptionDisposition](type=string); // Final reception outcome, including overlap, insufficient power or a geometric exclusion.
        @class(OpticalRadioMedium);
        @display("i=maritime/optical_medium");
}
