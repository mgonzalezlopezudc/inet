// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.optical;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

// Uniform solid-angle emitter, planar receiver aperture and exponential water extinction.
// Configure both antennas with unity gain and leave obstacle loss disabled.
module OpticalPathLoss extends Module like IPathLoss
{
    parameters:
        double wavelength @unit(m); // Declared optical profile wavelength
        double beamHalfAngle @unit(rad); // Maximum angular deviation from the transmitter's forward axis.
        double fieldOfViewHalfAngle @unit(rad); // Maximum incidence angle relative to the receiver aperture normal.
        double apertureArea @unit(m2); // Physical area of the planar receiving aperture.
        double extinctionCoefficient @unit(per_m); // Inverse metres
        double minimumDistance @unit(m); // Lower bound on range used in the gain calculation.
        double beamSteeringLimit @unit(rad) = default(0deg); // Ideal per-link correction from the transmitter's forward axis.
        double apertureSteeringLimit @unit(rad) = default(0deg); // Independent correction of the receiver normal towards the source.
        @class(OpticalPathLoss);
        @display("i=maritime/path_loss");
}
