// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.mobility.single;

import inet.mobility.base.MovingMobilityBase;

// 3D underwater mobility model combining commanded vehicle propulsion with a
// depth-stratified ocean current field (surface Ekman-like exponential shear,
// deep background flow, and optional tidal oscillation).
//
simple OceanCurrentMobility extends MovingMobilityBase
{
    parameters:
        double initialX @unit(m) = default(uniform(this.constraintAreaMinX, this.constraintAreaMaxX));
        double initialY @unit(m) = default(uniform(this.constraintAreaMinY, this.constraintAreaMaxY));
        double initialZ @unit(m) = default(nanToZero(uniform(this.constraintAreaMinZ, this.constraintAreaMaxZ)));
        bool initFromDisplayString = default(true);
        double initialHeading @unit(deg) = default(0deg); // Resting heading when faceForward=false
        double initialElevation @unit(deg) = default(0deg);
        double initialBank @unit(deg) = default(0deg);
        double speed @unit(mps) = default(0mps); // Commanded propulsion speed relative to water
        double initialMovementHeading @unit(deg) = default(0deg); // Commanded heading angle
        double initialMovementElevation @unit(deg) = default(0deg); // Commanded elevation angle
        double surfaceZ @unit(m) = default(0m); // Sea surface Z coordinate (depth = max(0, surfaceZ - z))
        double surfaceCurrentX @unit(mps) = default(0mps); // Surface horizontal current X component
        double surfaceCurrentY @unit(mps) = default(0mps); // Surface horizontal current Y component
        double currentDecayDepth @unit(m) = default(50m); // Exponential e-folding depth for surface current shear
        double deepCurrentX @unit(mps) = default(0mps); // Depth-independent background current X component
        double deepCurrentY @unit(mps) = default(0mps); // Depth-independent background current Y component
        double tidalAmplitudeX @unit(mps) = default(0mps); // Sinusoidal tidal current X amplitude
        double tidalAmplitudeY @unit(mps) = default(0mps); // Sinusoidal tidal current Y amplitude
        double tidalPeriod @unit(s) = default(44714s); // Tidal oscillation period (default: M2 12.42h tide)
        double heaveAmplitude @unit(m) = default(0m); // Sinusoidal vertical displacement about the drifting position
        double pitchAmplitude @unit(deg) = default(0deg); // Sinusoidal rotation about local Y, requires faceForward=false
        double wavePeriod @unit(s) = default(8s); // Period of the prescribed buoy motion
        @class(OceanCurrentMobility);
        @display("i=maritime/ocean_current");
}
