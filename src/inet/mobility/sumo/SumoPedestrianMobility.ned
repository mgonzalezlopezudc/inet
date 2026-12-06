//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.mobility.sumo;

import inet.mobility.base.MobilityBase;

// Holds the latest sampled Cartesian pose and motion of a SUMO pedestrian.
simple SumoPedestrianMobility extends MobilityBase
{
    parameters:
        string sumoManagerModule;
        string personId;
        double maxSpeed @unit(mps); // Upper speed bound used by the radio medium
        double initialX @unit(m) = default(0m);
        double initialY @unit(m) = default(0m);
        double initialZ @unit(m) = default(0m);
        double initialHeading @unit(deg) = default(0deg); // INET yaw before the first sample
        double initialElevation @unit(deg) = 0deg;
        double initialBank @unit(deg) = 0deg;
        coordinateSystemModule = "";
        @class(SumoPedestrianMobility);
}
