// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.optical;

import inet.physicallayer.wireless.common.propagation.ConstantSpeedPropagation;

// Uses positions and orientations at departure and applies one delay to the whole frame.
module OpticalPropagation extends ConstantSpeedPropagation
{
    parameters:
        double refractiveIndex; // Water refractive index used to derive propagation speed.
        propagationSpeed = 299792458mps / refractiveIndex;
        ignoreMovementDuringTransmission = true;
        ignoreMovementDuringPropagation = true;
        ignoreMovementDuringReception = true;
        @class(OpticalPropagation);
        @display("i=maritime/ssp_propagation");
}
