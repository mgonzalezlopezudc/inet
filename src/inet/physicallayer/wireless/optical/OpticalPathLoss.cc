// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/optical/OpticalPathLoss.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace inet::physicallayer {

Define_Module(OpticalPathLoss);

/** Holds the geometric power gain for a single optical reception. */
class OpticalPathLoss::ReceptionPathLoss : public IReceptionPathLoss
{
  public:
    explicit ReceptionPathLoss(double gain) : gain(gain) {}

    virtual double computePathLoss(Hz frequency) const override { return gain; }
    virtual std::ostream& printToStream(std::ostream& stream, int level, int evFlags) const override
    {
        return stream << "OpticalReceptionPathLoss, gain = " << gain;
    }

  private:
    const double gain;
};

static double angleToChordSquared(double halfAngle)
{
    if (!std::isfinite(halfAngle) || halfAngle <= 0 || halfAngle > M_PI_2)
        throw cRuntimeError("Optical half angles must be in (0, pi/2] radians");
    const double chord = 2 * std::sin(halfAngle / 2);
    const double squared = chord * chord;
    if (squared <= 0)
        throw cRuntimeError("Optical half angle is too small to compute a positive squared chord");
    return squared;
}

static bool normalizeDirection(const Coord& direction, Coord& normalized)
{
    if (!std::isfinite(direction.x) || !std::isfinite(direction.y) || !std::isfinite(direction.z))
        return false;
    const double scale = std::max({std::abs(direction.x), std::abs(direction.y), std::abs(direction.z)});
    if (scale == 0)
        return false;
    const Coord scaled(direction.x / scale, direction.y / scale, direction.z / scale);
    normalized = scaled / scaled.length();
    return true;
}

static bool inCone(const Coord& difference, double chordSquared)
{
    constexpr double relativeSlack = 8 * std::numeric_limits<double>::epsilon();
    return difference.squareLength() <= chordSquared * (1 + relativeSlack);
}

OpticalPathLoss::Geometry::Geometry(double beamHalfAngle, double fieldOfViewHalfAngle, double apertureArea,
                                   double extinctionCoefficient, double minimumDistance) :
    beamChordSquared(angleToChordSquared(beamHalfAngle)),
    fieldOfViewChordSquared(angleToChordSquared(fieldOfViewHalfAngle)),
    apertureRadius(std::sqrt(apertureArea) / std::sqrt(M_PI)),
    extinctionCoefficient(extinctionCoefficient),
    minimumDistance(minimumDistance)
{
    if (!std::isfinite(apertureArea) || apertureArea <= 0)
        throw cRuntimeError("Optical aperture area must be finite and positive");
    if (!std::isfinite(extinctionCoefficient) || extinctionCoefficient < 0)
        throw cRuntimeError("Optical extinction coefficient must be finite and nonnegative");
    if (!std::isfinite(minimumDistance) || minimumDistance <= 0)
        throw cRuntimeError("Optical minimum distance must be finite and positive");
}

double OpticalPathLoss::Geometry::getBeamSolidAngle() const
{
    return M_PI * beamChordSquared;
}

OpticalPathLoss::Geometry::Result OpticalPathLoss::Geometry::computeGain(const Coord& transmitterPosition,
        const Coord& receiverPosition, const Coord& beamAxis, const Coord& receiverNormal) const
{
    const Coord displacement = receiverPosition - transmitterPosition;
    const double distance = std::hypot(displacement.x, displacement.y, displacement.z);
    if (!std::isfinite(distance) || distance == 0)
        return {0, LinkStatus::INVALID_GEOMETRY};
    const double apertureRatio = apertureRadius / distance;
    if (distance < minimumDistance || apertureRatio > 0.01)
        return {0, LinkStatus::NEAR_FIELD};

    Coord emitter;
    Coord normal;
    if (!normalizeDirection(beamAxis, emitter) || !normalizeDirection(receiverNormal, normal))
        return {0, LinkStatus::INVALID_GEOMETRY};
    const Coord ray(displacement.x / distance, displacement.y / distance, displacement.z / distance);
    if (!inCone(emitter - ray, beamChordSquared))
        return {0, LinkStatus::OUTSIDE_BEAM};
    if (!inCone(normal + ray, fieldOfViewChordSquared))
        return {0, LinkStatus::OUTSIDE_FIELD_OF_VIEW};

    const double cosine = std::clamp(-(normal * ray), 0.0, 1.0);
    // Divide the square roots before squaring to avoid overflow in r².
    const double projectedRatio = apertureRatio * std::sqrt(cosine) / std::sqrt(beamChordSquared);
    const double gain = std::min(projectedRatio * projectedRatio, 1.0) * std::exp(-extinctionCoefficient * distance);
    return {gain, LinkStatus::IN_DOMAIN};
}

void OpticalPathLoss::initialize(int stage)
{
    PathLossBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        wavelength = m(par("wavelength"));
        if (!std::isfinite(wavelength.get()) || wavelength.get() <= 0)
            throw cRuntimeError("Optical wavelength must be finite and positive");
        geometry.emplace(par("beamHalfAngle"), par("fieldOfViewHalfAngle"), par("apertureArea"),
                         par("extinctionCoefficient"), par("minimumDistance"));
    }
}

Ptr<const IReceptionPathLoss> OpticalPathLoss::computeReceptionPathLoss(const IRadio *receiverRadio,
        const ITransmission *transmission, const IArrival *arrival) const
{
    return makeShared<ReceptionPathLoss>(computeLinkGain(transmission, arrival).gain);
}

OpticalPathLoss::Geometry::Result OpticalPathLoss::computeLinkGain(const ITransmission *transmission, const IArrival *arrival) const
{
    return geometry->computeGain(transmission->getStartPosition(), arrival->getStartPosition(),
            transmission->getStartOrientation().rotate(Coord::X_AXIS),
            arrival->getStartOrientation().rotate(Coord::X_AXIS));
}

} // namespace inet::physicallayer
