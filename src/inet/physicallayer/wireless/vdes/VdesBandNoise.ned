// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.backgroundnoise.IsotropicScalarBackgroundNoise;

// Scales the configured reference noise power to the width of the current listening
// band. This lets services with different channel widths use one background noise model.
//
module VdesBandNoise extends IsotropicScalarBackgroundNoise
{
    parameters:
        power = default(-117dBm);
        bandwidth = default(25kHz);
        @class(VdesBandNoise);
        @display("i=maritime/rf_band_noise");
}
