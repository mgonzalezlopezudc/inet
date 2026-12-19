// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acoustic/AcousticSspPropagation.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "inet/physicallayer/wireless/common/signal/Arrival.h"
#include "inet/physicallayer/wireless/acoustic/AcousticPathLoss.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"

namespace inet {
namespace physicallayer {

Define_Module(AcousticSspPropagation);

namespace {
// 8-point Gauss-Legendre nodes and weights on [0, 1]
constexpr double kGlNodes[8] = {
    0.019855071751231884, 0.101666761293186630, 0.237233795041835507, 0.408282678752175098,
    0.591717321247824902, 0.762766204958164493, 0.898333238706813370, 0.980144928248768116
};
constexpr double kGlWeights[8] = {
    0.050614268145188130, 0.111190517226687235, 0.156853322938943644, 0.181341891689180991,
    0.181341891689180991, 0.156853322938943644, 0.111190517226687235, 0.050614268145188130
};
} // namespace

void AcousticSspPropagation::initialize(int stage)
{
    PropagationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const char *profileName = par("profile").stringValue();
        if (std::strcmp(profileName, "constant") == 0)
            profile = Profile::CONSTANT;
        else if (std::strcmp(profileName, "linear") == 0)
            profile = Profile::LINEAR;
        else if (std::strcmp(profileName, "munk") == 0)
            profile = Profile::MUNK;
        else
            throw cRuntimeError("Unknown acoustic SSP profile '%s'", profileName);

        surfaceZ = par("surfaceZ").doubleValueInUnit("m");
        soundSpeedGradient = par("soundSpeedGradient").doubleValue();
        minSoundSpeed = par("minSoundSpeed").doubleValueInUnit("mps");
        refract = par("refract");
        bottomDepth = par("bottomDepth").doubleValueInUnit("m");
        const auto boundary = par("reflection").stdstringValue();
        if (boundary == "surface")
            reflection = Reflection::SURFACE;
        else if (boundary == "bottom")
            reflection = Reflection::BOTTOM;
        else if (boundary != "none")
            throw cRuntimeError("Unknown acoustic reflection boundary '%s'", boundary.c_str());
        reflectionPower = par("reflectionPower");
        if (!std::isfinite(reflectionPower) || reflectionPower < 0 || reflectionPower > 1 || (!hasReflection() && reflectionPower != 1))
            throw cRuntimeError("reflectionPower must be in [0,1] and requires a selected boundary when different from one");
        if (hasReflection() && (profile != Profile::CONSTANT || !std::isfinite(surfaceZ) || !std::isfinite(bottomDepth) ||
                                bottomDepth <= 0 || !std::isfinite(propagationSpeed.get()) || propagationSpeed.get() <= 0))
            throw cRuntimeError("Reflection requires constant sound speed and a finite water column with positive bottomDepth");
        if (refract && (profile != Profile::LINEAR || !std::isfinite(surfaceZ) || !std::isfinite(soundSpeedGradient) ||
                        !std::isfinite(bottomDepth) || bottomDepth <= 0 || !std::isfinite(propagationSpeed.get()) || propagationSpeed.get() <= 0))
            throw cRuntimeError("Refraction requires a finite linear profile, positive surface speed and positive bottomDepth");
        munkAxisDepth = par("munkAxisDepth").doubleValueInUnit("m");
        munkAxisSpeed = par("munkAxisSpeed").doubleValueInUnit("mps");
        munkScaleDepth = par("munkScaleDepth").doubleValueInUnit("m");
        munkEpsilon = par("munkEpsilon").doubleValue();

        if (!std::isfinite(minSoundSpeed) || minSoundSpeed <= 0)
            throw cRuntimeError("minSoundSpeed must be finite and positive");
        if (!std::isfinite(munkAxisSpeed) || munkAxisSpeed <= 0 || !std::isfinite(munkScaleDepth) || munkScaleDepth <= 0)
            throw cRuntimeError("Munk profile parameters must be finite and positive");
    }
}

double AcousticSspPropagation::computeSoundSpeedAtDepth(double depthMeters) const
{
    const double d = std::max(0.0, depthMeters);
    if (profile == Profile::CONSTANT)
        return propagationSpeed.get();
    if (profile == Profile::LINEAR)
        return std::max(minSoundSpeed, propagationSpeed.get() + soundSpeedGradient * d);
    // Canonical Munk deep-ocean profile: c(d) = c_axis * (1 + eps * (z_tilde + exp(-z_tilde) - 1))
    const double zTilde = 2.0 * (d - munkAxisDepth) / munkScaleDepth;
    const double speed = munkAxisSpeed * (1.0 + munkEpsilon * (zTilde + std::exp(-zTilde) - 1.0));
    return std::max(minSoundSpeed, speed);
}

double AcousticSspPropagation::computeRefractedTime(const Coord& start, const Coord& end, double distance) const
{
    const double d1 = surfaceZ - start.z;
    const double d2 = surfaceZ - end.z;
    const double g = soundSpeedGradient;
    const double c1 = propagationSpeed.get() + g * d1;
    const double c2 = propagationSpeed.get() + g * d2;
    if (!std::isfinite(distance) || !std::isfinite(c1) || !std::isfinite(c2) ||
        std::min(d1, d2) < 0 || std::max(d1, d2) > bottomDepth || std::min(c1, c2) < minSoundSpeed)
        throw cRuntimeError("Refracted ray endpoints must lie in the unclamped water column");
    if (g == 0 || distance == 0)
        return distance / c1;

    // At horizontal fraction u, c(ray)^2 = c(chord)^2 + g^2 D^2 u(1-u).
    // Only the interior maximum can cross the faster boundary. The slowest
    // point is always an endpoint. Vertical paths have no interior extremum.
    const double range = std::hypot(end.x - start.x, end.y - start.y);
    if (range > 0) {
        const double u = 0.5 + (d2 - d1) * (c1 + c2) / (2 * g * range * range);
        if (u > 0 && u < 1) {
            const double chordSpeed = c1 + u * (c2 - c1);
            const double offset = distance * std::sqrt(u * (1 - u));
            const double raySpeed = std::hypot(chordSpeed, g * offset);
            // Rationalize the speed difference for nearly uniform profiles.
            const double depth = d1 + u * (d2 - d1) + g * offset * offset / (raySpeed + chordSpeed);
            if (depth < 0 || depth > bottomDepth)
                throw cRuntimeError("Direct refracted ray crosses the surface or bottom");
        }
    }
    // Integrated slowness along the arc, also valid for a vertical path.
    const double x = std::abs(g) * distance / (2 * std::sqrt(c1 * c2));
    return 2 * std::asinh(x) / std::abs(g);
}

Coord AcousticSspPropagation::computeImagePosition(const Coord& position) const
{
    if (!hasReflection())
        return position;
    const double depth = surfaceZ - position.z;
    if (!std::isfinite(depth) || depth <= 0 || depth >= bottomDepth)
        throw cRuntimeError("Reflected path endpoints must be strictly between the surface and bottom");
    const double boundaryZ = reflection == Reflection::SURFACE ? surfaceZ : surfaceZ - bottomDepth;
    return Coord(position.x, position.y, 2 * boundaryZ - position.z);
}

double AcousticSspPropagation::computeTravelTimeSeconds(const Coord& startPosition, const Coord& endPosition) const
{
    if (hasReflection()) {
        // Validate both endpoints, but mirror just one across the boundary.
        computeImagePosition(endPosition);
        return computeImagePosition(startPosition).distance(endPosition) / propagationSpeed.get();
    }
    const double distance = startPosition.distance(endPosition);
    if (refract)
        return computeRefractedTime(startPosition, endPosition, distance);
    if (distance == 0.0)
        return 0.0;
    if (profile == Profile::CONSTANT)
        return distance / propagationSpeed.get();

    double slownessAvg = 0.0;
    for (int i = 0; i < 8; i++) {
        const double u = kGlNodes[i];
        const double z = startPosition.z + u * (endPosition.z - startPosition.z);
        const double depth = std::max(0.0, surfaceZ - z);
        slownessAvg += kGlWeights[i] / computeSoundSpeedAtDepth(depth);
    }
    return distance * slownessAvg;
}

std::ostream& AcousticSspPropagation::printToStream(std::ostream& stream, int level, int evFlags) const
{
    stream << "AcousticSspPropagation";
    if (level <= PRINT_LEVEL_TRACE)
        stream << EV_FIELD(surfaceZ) << EV_FIELD(soundSpeedGradient);
    return PropagationBase::printToStream(stream, level);
}

const IArrival *AcousticSspPropagation::computeArrival(const ITransmission *transmission, IMobility *mobility) const
{
    if (hasReflection() && !dynamic_cast<const AcousticPathLoss *>(transmission->getMedium()->getPathLoss()))
        throw cRuntimeError("Reflected acoustic propagation requires AcousticPathLoss");
    arrivalComputationCount++;
    const simtime_t startTime = transmission->getStartTime();
    const simtime_t endTime = transmission->getEndTime();
    const Coord& startPosition = transmission->getStartPosition();
    const Coord& startArrivalPosition = mobility->getCurrentPosition();
    const simtime_t startPropagationTime = computeTravelTimeSeconds(startPosition, startArrivalPosition);
    const simtime_t startArrivalTime = startTime + startPropagationTime;
    const Quaternion& startArrivalOrientation = mobility->getCurrentAngularPosition();
    const simtime_t preambleDuration = transmission->getPreambleDuration();
    const simtime_t headerDuration = transmission->getHeaderDuration();
    const simtime_t dataDuration = transmission->getDataDuration();
    return new Arrival(startPropagationTime, startPropagationTime, startArrivalTime, endTime + startPropagationTime,
            preambleDuration, headerDuration, dataDuration,
            startArrivalPosition, startArrivalPosition, startArrivalOrientation, startArrivalOrientation);
}

} // namespace physicallayer
} // namespace inet
