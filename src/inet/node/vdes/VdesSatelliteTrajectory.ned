// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.vdes;

import inet.mobility.base.MovingMobilityBase;
import inet.mobility.contract.IMobility;

// Interpolates satellite position between time-ordered samples in Earth-centered,
// Earth-fixed coordinates. Use the same Earth reference for the vessel positions and
// provide samples spanning the experiment.
//
simple VdesSatelliteTrajectory extends MovingMobilityBase like IMobility
{
    parameters:
        xml trajectory;  // Ordered sample elements with time in seconds and x, y, z in ECEF meters.
        faceForward = default(false);
        @class(vdes::sat::VdesSatelliteTrajectory);
        @display("i=maritime/satellite_orbit");
}
