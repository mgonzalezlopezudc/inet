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
        double beamHalfAngle @unit(rad);
        double fieldOfViewHalfAngle @unit(rad);
        double apertureArea @unit(m2);
        double extinctionCoefficient @unit(per_m); // Inverse metres
        double minimumDistance @unit(m);
        @class(OpticalPathLoss);
        @display("i=block/control");
}
