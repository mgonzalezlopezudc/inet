// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.common.pathloss;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

// Smooth spherical-Earth diffraction over a uniform surface, using ITU-R
// P.526-16 Annex 1 sections 3.2 and 3.1.1 at frequencies of at least 10 MHz.
// The first residue term limits accuracy as specified by equations (19)-(20).
// Requires positive antenna heights in a WGS84 ECEF scene and K <= 1 when
// diffraction fields are evaluated. Use an unrestricted radio medium.
module SphericalEarthDiffractionPathLoss extends Module like IPathLoss
{
    parameters:
        string coordinateSystemModule = default("^.^.geographicCoordinateSystem"); // Path to the geographic coordinate system used for scene conversion.
        double effectiveEarthRadiusFactor = default(4.0 / 3.0); // Multiplier applied to Earth radius to model atmospheric refraction.
        double seaLevelAltitude @unit(m) = default(0m); // Altitude used as the zero reference for antenna heights.
        double relativePermittivity = default(80); // Dielectric constant of the modeled surface relative to vacuum.
        double conductivity = default(5); // S/m
        string polarization @enum("horizontal","vertical") = default("vertical"); // Electric field orientation relative to the surface.
        @class(SphericalEarthDiffractionPathLoss);
        @display("i=block/control");
}
