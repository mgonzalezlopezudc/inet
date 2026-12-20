// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.optical;

import inet.mobility.base.MobilityBase;

// Co-located antenna with sampled, rate-limited pointing towards a single peer.
// The pointing direction is held until the next sample.
simple OpticalTrackingMobility extends MobilityBase
{
    parameters:
        string sourceMobility;
        string targetMobility;
        double sampleInterval @unit(s);
        double acquisitionDelay @unit(s) = default(0s);
        double degreesPerSecond; // Maximum angular change per interval, in degrees per second.
        double headingBias @unit(rad) = default(0deg); // Sensor bias about the global vertical.
        double joulesPerRadian @unit(J) = default(0J); // Illustrative actuator cost per radian rotated.
        @class(OpticalTrackingMobility);
        @signal[pointingError](type=double);
        @statistic[pointingError](source=pointingError; unit=rad; record=vector);
        @signal[steeringEnergy](type=double);
        @statistic[steeringEnergy](source=steeringEnergy; unit=J; record=vector,last);
        @display("i=maritime/optical_gimbal");
}
