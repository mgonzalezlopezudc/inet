// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

import inet.physicallayer.wireless.common.analogmodel.dimensional.DimensionalMediumAnalogModel;

// Adds time-shifted ray powers without phase. Requires whole-packet reception,
// isotropic antennas and AcousticPathLoss without Doppler or obstacle loss.
module AcousticMultipathAnalogModel extends DimensionalMediumAnalogModel
{
    parameters:
        attenuateWithCenterFrequency = true;
        @class(AcousticMultipathAnalogModel);
        @display("i=maritime/acoustic_multipath");
}
