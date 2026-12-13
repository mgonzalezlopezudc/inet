// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.common.pathloss;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

// Coherent direct and reflected paths above a flat Cartesian surface at z=0.
// The two rays use the direct-path spreading factor. Co-located and very
// short links have bounded gain. This model does not describe near-field coupling.
// Use an unrestricted radio medium since a distance-only range is unspecified.
module LossyTwoRayInterference extends Module like IPathLoss
{
    parameters:
        double relativePermittivity = default(80); // Dielectric constant of the modeled surface relative to vacuum.
        double conductivity = default(5); // S/m
        string polarization @enum("horizontal","vertical") = default("vertical"); // Electric field orientation relative to the surface.
        @class(LossyTwoRayInterference);
        @display("i=block/control");
}
