// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

import inet.physicallayer.wireless.common.base.packetlevel.PropagationBase;

// Depth-dependent underwater acoustic propagation model supporting constant,
// linear thermocline, and canonical Munk deep-ocean sound-speed profiles (SSP).
// Travel time along a 3D slant path is computed by integrating slowness 1/c(z)
// using 8-point Gauss-Legendre quadrature. With refract enabled the linear
// profile uses the exact direct circular ray inside one water column.
//
module AcousticSspPropagation extends PropagationBase
{
    parameters:
        propagationSpeed = default(1500mps); // Nominal / surface sound speed c0
        string profile @enum("constant","linear","munk") = default("constant"); // Sound-speed profile type
        double surfaceZ @unit(m) = default(0m); // Vertical coordinate of sea surface (depth = max(0, surfaceZ - z))
        bool refract = default(false); // Linear profile only. Reject rays crossing a boundary or entering the speed clamp.
        double bottomDepth @unit(m) = default(0m); // Positive depth below surfaceZ required for refraction or reflection.
        string reflection @enum("none","surface","bottom") = default("none"); // Select one reflected path in place of the direct path. Requires constant speed and AcousticPathLoss.
        double reflectionPower = default(1); // Fraction of incident power retained at the selected boundary.
        double soundSpeedGradient = default(-0.05); // Linear profile dc/d(depth) in (m/s)/m (negative = downward-refracting thermocline)
        double minSoundSpeed @unit(mps) = default(1400mps); // Lower physical clamp for linear sound-speed profiles
        double munkAxisDepth @unit(m) = default(1300m); // SOFAR channel axis depth for Munk profile
        double munkAxisSpeed @unit(mps) = default(1492mps); // Sound speed at SOFAR axis for Munk profile
        double munkScaleDepth @unit(m) = default(1300m); // Vertical scale depth B for Munk profile
        double munkEpsilon = default(0.00737); // Perturbation coefficient epsilon for Munk profile
        @class(AcousticSspPropagation);
        @display("i=maritime/ssp_propagation");
}
