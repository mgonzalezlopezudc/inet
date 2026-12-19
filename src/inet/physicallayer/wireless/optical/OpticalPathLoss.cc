// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/optical/OpticalPathLoss.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "inet/common/ModuleAccess.h"
#include "inet/mobility/contract/IMobility.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet::physicallayer {

Define_Module(OpticalPathLoss);

// Evaluate the same far-field gain as the PHY at the current antenna poses.
// This is an ideal geometry estimate. The PHY still decides the later arrival.
static cNEDValue nedf_opticalLinkAvailable(cComponent *context, cNEDValue argv[], int argc)
{
    auto network = context->getSimulation()->getSystemModule();
    auto pathLoss = check_and_cast<OpticalPathLoss *>(network->getModuleByPath(argv[0].stringValue()));
    auto transmitter = network->getModuleByPath(argv[1].stringValue());
    auto receiver = network->getModuleByPath(argv[2].stringValue());
    if (!transmitter || !receiver)
        throw cRuntimeError("opticalLinkAvailable needs a transmitter and receiver interface");
    auto tx = check_and_cast<IRadio *>(transmitter->getSubmodule("radio"))->getAntenna()->getMobility();
    auto rx = check_and_cast<IRadio *>(receiver->getSubmodule("radio"))->getAntenna()->getMobility();
    auto link = pathLoss->getGeometry().computeGain(tx->getCurrentPosition(), rx->getCurrentPosition(),
            tx->getCurrentAngularPosition().rotate(Coord::X_AXIS), rx->getCurrentAngularPosition().rotate(Coord::X_AXIS));
    return link.status == OpticalPathLoss::LinkStatus::IN_DOMAIN &&
           transmitter->par("emittedPower").doubleValueInUnit("W") * link.gain >= receiver->par("sensitivity").doubleValueInUnit("W");
}

Define_NED_Function2(nedf_opticalLinkAvailable,
        "bool opticalLinkAvailable(string pathLoss, string transmitter, string receiver)",
        "wireless",
        "Checks instantaneous far-field power using an OpticalPathLoss and two OpticalInterface paths relative to the network.");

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

// Steering changes pointing error, leaving beam solid angle and emitted power intact.
static double residualChordSquared(double chordSquared, double limit)
{
    if (limit == 0)
        return chordSquared;
    double halfError = std::asin(std::min(1.0, std::sqrt(chordSquared) / 2));
    double residualChord = 2 * std::sin(std::max(0.0, halfError - limit / 2));
    return residualChord * residualChord;
}

static bool inCone(double errorSquared, double chordSquared)
{
    constexpr double relativeSlack = 8 * std::numeric_limits<double>::epsilon();
    return errorSquared <= chordSquared * (1 + relativeSlack);
}

OpticalPathLoss::Geometry::Geometry(double beamHalfAngle, double fieldOfViewHalfAngle, double apertureArea,
                                   double extinctionCoefficient, double minimumDistance,
                                   double beamSteeringLimit, double apertureSteeringLimit) :
    beamChordSquared(angleToChordSquared(beamHalfAngle)),
    fieldOfViewChordSquared(angleToChordSquared(fieldOfViewHalfAngle)),
    apertureRadius(std::sqrt(apertureArea) / std::sqrt(M_PI)),
    extinctionCoefficient(extinctionCoefficient),
    minimumDistance(minimumDistance),
    beamSteeringLimit(beamSteeringLimit),
    apertureSteeringLimit(apertureSteeringLimit)
{
    if (!(beamSteeringLimit >= 0 && beamSteeringLimit <= M_PI_2 &&
          apertureSteeringLimit >= 0 && apertureSteeringLimit <= M_PI_2))
        throw cRuntimeError("Optical steering limits must be in [0, pi/2] radians");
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
    if (!inCone(residualChordSquared((emitter - ray).squareLength(), beamSteeringLimit), beamChordSquared))
        return {0, LinkStatus::OUTSIDE_BEAM};
    const double incidenceSquared = residualChordSquared((normal + ray).squareLength(), apertureSteeringLimit);
    if (!inCone(incidenceSquared, fieldOfViewChordSquared))
        return {0, LinkStatus::OUTSIDE_FIELD_OF_VIEW};

    const double cosine = std::clamp(apertureSteeringLimit == 0 ? -(normal * ray) : 1 - incidenceSquared / 2, 0.0, 1.0);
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
                         par("extinctionCoefficient"), par("minimumDistance"),
                         par("beamSteeringLimit"), par("apertureSteeringLimit"));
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
