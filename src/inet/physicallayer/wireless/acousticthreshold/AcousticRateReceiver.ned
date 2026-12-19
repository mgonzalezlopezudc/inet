// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticthreshold;

// Fixed-bandwidth link abstraction. The required minimum SNIR scales
// linearly with bitrate relative to the reference setting.
module AcousticRateReceiver extends AcousticReceiver
{
    parameters:
        double referenceBitrate @unit(bps);
        snirThresholdMode = "min";
        ignoreInterference = false;
        @class(AcousticRateReceiver);
}
