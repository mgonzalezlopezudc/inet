// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.opticalradio;

import inet.physicallayer.wireless.common.medium.ScalarRadioMedium;
import inet.physicallayer.wireless.optical.OpticalPathLoss;
import inet.physicallayer.wireless.optical.OpticalPropagation;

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
        @signal[opticalReceptionDisposition](type=string);
        @class(OpticalRadioMedium);
}
