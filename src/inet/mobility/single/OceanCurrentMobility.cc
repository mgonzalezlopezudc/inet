// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/mobility/single/OceanCurrentMobility.h"

#include <algorithm>
#include <cmath>

#include "inet/common/INETMath.h"

namespace inet {

Define_Module(OceanCurrentMobility);

void OceanCurrentMobility::initialize(int stage)
{
    MovingMobilityBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        speed = par("speed").doubleValueInUnit("mps");
        rad heading = deg(std::fmod(par("initialMovementHeading").doubleValueInUnit("deg"), 360.0));
        rad elevation = deg(std::fmod(par("initialMovementElevation").doubleValueInUnit("deg"), 360.0));
        Coord direction = Quaternion(EulerAngles(heading, -elevation, rad(0))).rotate(Coord::X_AXIS);
        commandedVelocity = direction * speed;

        surfaceZ = par("surfaceZ").doubleValueInUnit("m");
        surfaceCurrentX = par("surfaceCurrentX").doubleValueInUnit("mps");
        surfaceCurrentY = par("surfaceCurrentY").doubleValueInUnit("mps");
        currentDecayDepth = par("currentDecayDepth").doubleValueInUnit("m");
        deepCurrentX = par("deepCurrentX").doubleValueInUnit("mps");
        deepCurrentY = par("deepCurrentY").doubleValueInUnit("mps");
        tidalAmplitudeX = par("tidalAmplitudeX").doubleValueInUnit("mps");
        tidalAmplitudeY = par("tidalAmplitudeY").doubleValueInUnit("mps");
        tidalPeriod = par("tidalPeriod").doubleValueInUnit("s");
        heaveAmplitude = par("heaveAmplitude").doubleValueInUnit("m");
        pitchAmplitude = par("pitchAmplitude").doubleValueInUnit("rad");
        double wavePeriod = par("wavePeriod").doubleValueInUnit("s");
        if (!std::isfinite(wavePeriod) || wavePeriod <= 0 ||
            !std::isfinite(heaveAmplitude) || heaveAmplitude < 0 ||
            !std::isfinite(pitchAmplitude) || pitchAmplitude < 0 || (pitchAmplitude > 0 && faceForward))
            throw cRuntimeError("Invalid buoy motion: use finite nonnegative amplitudes, positive period and faceForward=false for pitch");
        waveRate = 2 * M_PI / wavePeriod;

        if (!std::isfinite(currentDecayDepth) || currentDecayDepth <= 0.0)
            throw cRuntimeError("currentDecayDepth must be finite and positive");
        if (!std::isfinite(tidalPeriod) || tidalPeriod <= 0.0)
            throw cRuntimeError("tidalPeriod must be finite and positive");

        const double depth = std::max(0.0, surfaceZ - lastPosition.z);
        lastVelocity = commandedVelocity + computeCurrentVelocity(depth, simTime().dbl());
        stationary = getMaxSpeed() == 0 && pitchAmplitude == 0;
    }
}

Coord OceanCurrentMobility::computeCurrentVelocity(double depthMeters, double timeSec) const
{
    const double d = std::max(0.0, depthMeters);
    const double decay = std::exp(-d / currentDecayDepth);
    const double phase = 2.0 * M_PI * timeSec / tidalPeriod;
    const double u = surfaceCurrentX * decay + deepCurrentX + tidalAmplitudeX * std::sin(phase);
    const double v = surfaceCurrentY * decay + deepCurrentY + tidalAmplitudeY * std::cos(phase);
    return Coord(u, v, 0.0);
}

double OceanCurrentMobility::getMaxSpeed() const
{
    const double maxCurrX = std::abs(surfaceCurrentX) + std::abs(deepCurrentX) + std::abs(tidalAmplitudeX);
    const double maxCurrY = std::abs(surfaceCurrentY) + std::abs(deepCurrentY) + std::abs(tidalAmplitudeY);
    return std::abs(speed) + std::hypot(maxCurrX, maxCurrY) + heaveAmplitude * waveRate;
}

void OceanCurrentMobility::initializePosition()
{
    restingOrientation = lastOrientation;
    lastVelocity.z += heaveAmplitude * waveRate;
    if (pitchAmplitude > 0)
        orient();
    MovingMobilityBase::initializePosition();
}

void OceanCurrentMobility::orient()
{
    if (pitchAmplitude == 0)
        MovingMobilityBase::orient();
    else {
        double pitch = pitchAmplitude * std::sin(waveRate * simTime().dbl());
        lastOrientation = restingOrientation * Quaternion(EulerAngles(rad(0), rad(pitch), rad(0)));
        // An offset antenna needs the angular velocity in the world frame.
        double rate = pitchAmplitude * waveRate * std::cos(waveRate * simTime().dbl());
        lastAngularVelocity = Quaternion(restingOrientation.rotate(Coord::Y_AXIS), rate);
    }
}

void OceanCurrentMobility::move()
{
    const double elapsedTime = (simTime() - lastUpdate).dbl();
    const double depth = std::max(0.0, surfaceZ - lastPosition.z);
    lastVelocity = commandedVelocity + computeCurrentVelocity(depth, simTime().dbl());
    lastPosition += lastVelocity * elapsedTime;
    if (heaveAmplitude > 0) {
        // Use the exact displacement, independent of how often the radio samples position.
        lastPosition.z += heaveAmplitude * (std::sin(waveRate * simTime().dbl()) - std::sin(waveRate * lastUpdate.dbl()));
        lastVelocity.z += heaveAmplitude * waveRate * std::cos(waveRate * simTime().dbl());
    }

    Coord dummyCoord;
    handleIfOutside(REFLECT, dummyCoord, lastVelocity);
}

} // namespace inet
