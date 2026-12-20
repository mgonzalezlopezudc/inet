// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.pathloss.FreeSpacePathLoss;

// Applies a slant range limit and Earth visibility test to satellite links. A path
// through the WGS84 ellipsoid has zero gain. Use Earth-centered coordinates for the
// geometry.
//
module VdeSatellitePathLoss extends FreeSpacePathLoss
{
    parameters:
        @class(VdeSatellitePathLoss);
        @display("i=maritime/path_loss");
}
