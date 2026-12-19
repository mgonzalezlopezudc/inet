// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acoustic/AcousticPathLoss.h"
#include "inet/physicallayer/wireless/acoustic/AcousticSspPropagation.h"

#include <cmath>
#include <limits>

#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadioMedium.h"

namespace inet {
namespace physicallayer {

Define_Module(AcousticPathLoss);

namespace {
class AcousticReceptionPathLoss : public IReceptionPathLoss
{
  protected:
    const AcousticPathLoss *pathLoss;
    mps propagationSpeed;
    m distance;
    double radialSpeed;
    double reflectionPower;

  public:
    AcousticReceptionPathLoss(const AcousticPathLoss *pathLoss, mps propagationSpeed, m distance, double radialSpeed, double reflectionPower) :
        pathLoss(pathLoss), propagationSpeed(propagationSpeed), distance(distance), radialSpeed(radialSpeed), reflectionPower(reflectionPower) {}

    virtual double computePathLoss(Hz frequency) const override
    {
        const double baseGain = pathLoss->computeDistancePathLoss(propagationSpeed, frequency, distance);
        const double df = AcousticPathLoss::computeDopplerShiftHz(frequency.get(), radialSpeed, propagationSpeed.get());
        return baseGain * pathLoss->computeDopplerGainFactor(df) * reflectionPower;
    }

    virtual std::ostream& printToStream(std::ostream& stream, int level, int evFlags) const override
    {
        return stream << "AcousticReceptionPathLoss, distance = " << distance << ", radialSpeed = " << radialSpeed << " m/s, reflectionPower = " << reflectionPower;
    }
};
} // namespace

void AcousticPathLoss::initialize(int stage)
{
    PathLossBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        referenceDistance = m(par("referenceDistance"));
        spreadingFactor = par("spreadingFactor");
        enableDopplerPenalty = par("enableDopplerPenalty");
        dopplerCoherenceBandwidthHz = par("dopplerCoherenceBandwidth").doubleValueInUnit("Hz");
        if (!std::isfinite(referenceDistance.get()) || referenceDistance <= m(0))
            throw cRuntimeError("referenceDistance must be finite and positive");
        if (!std::isfinite(spreadingFactor) || spreadingFactor <= 0)
            throw cRuntimeError("spreadingFactor must be finite and positive");
        if (!std::isfinite(dopplerCoherenceBandwidthHz) || dopplerCoherenceBandwidthHz <= 0)
            throw cRuntimeError("dopplerCoherenceBandwidth must be finite and positive");
    }
}

double AcousticPathLoss::computeRadialSpeed(const Coord& txPos, const Coord& txVel, const Coord& rxPos, const Coord& rxVel)
{
    const Coord delta = rxPos - txPos;
    const double dist = delta.length();
    if (!std::isfinite(dist) || dist == 0.0)
        return 0.0;
    const Coord unit = delta / dist;
    return (txVel - rxVel) * unit;
}

double AcousticPathLoss::computeDopplerShiftHz(double frequencyHz, double radialSpeedMps, double soundSpeedMps)
{
    if (!std::isfinite(frequencyHz) || !std::isfinite(radialSpeedMps) || !std::isfinite(soundSpeedMps) || soundSpeedMps <= 0.0)
        return 0.0;
    return std::abs(frequencyHz * radialSpeedMps / soundSpeedMps);
}

double AcousticPathLoss::computeDopplerGainFactor(double dopplerShiftHz) const
{
    if (!enableDopplerPenalty || !std::isfinite(dopplerShiftHz) || dopplerShiftHz <= 0.0)
        return 1.0;
    const double ratio = dopplerShiftHz / dopplerCoherenceBandwidthHz;
    return 1.0 / (1.0 + ratio * ratio);
}

double AcousticPathLoss::computeAbsorptionPerMeter(Hz frequency) const
{
    double kilohertz = frequency.get<kHz>();
    if (!std::isfinite(kilohertz) || kilohertz <= 0)
        throw cRuntimeError("Acoustic frequency must be finite and positive");
    // Thorp's empirical coefficient is in dB/km for frequency in kHz.
    double squaredFrequency = kilohertz * kilohertz;
    double absorptionPerKilometer = 0.11 / (1 + 1 / squaredFrequency) + 44 / (1 + 4100 / squaredFrequency) + 0.000275 * squaredFrequency + 0.003;
    if (!std::isfinite(absorptionPerKilometer))
        throw cRuntimeError("Acoustic absorption is unrepresentable at the given frequency");
    return absorptionPerKilometer / 1000;
}

double AcousticPathLoss::computeTransmissionLoss(m distance, double absorptionPerMeter) const
{
    if (distance <= referenceDistance)
        return 0;
    double spreadingLoss = 10 * spreadingFactor * (std::log10(distance.get()) - std::log10(referenceDistance.get()));
    return spreadingLoss + absorptionPerMeter * (distance - referenceDistance).get();
}

double AcousticPathLoss::computeDistancePathLoss(mps propagationSpeed, Hz frequency, m distance) const
{
    if (!std::isfinite(distance.get()) || distance < m(0))
        throw cRuntimeError("Acoustic path distance must be finite and nonnegative");
    return std::pow(10, -computeTransmissionLoss(distance, computeAbsorptionPerMeter(frequency)) / 10);
}

Ptr<const IReceptionPathLoss> AcousticPathLoss::computeReceptionPathLoss(const IRadio *receiverRadio,
        const ITransmission *transmission, const IArrival *arrival) const
{
    const auto *propagation = dynamic_cast<const AcousticSspPropagation *>(transmission->getMedium()->getPropagation());
    const bool reflected = propagation && propagation->hasReflection();
    if (!enableDopplerPenalty && !reflected)
        return PathLossBase::computeReceptionPathLoss(receiverRadio, transmission, arrival);
    const Coord txPos = reflected ? propagation->computeImagePosition(transmission->getStartPosition()) : transmission->getStartPosition();
    const Coord& rxPos = arrival->getStartPosition();
    const m distance(rxPos.distance(txPos));
    const mps propagationSpeed = transmission->getMedium()->getPropagation()->getPropagationSpeed();
    const double reflectionPower = reflected ? propagation->getReflectionPower() : 1;
    if (!enableDopplerPenalty)
        return makeShared<AcousticReceptionPathLoss>(this, propagationSpeed, distance, 0, reflectionPower);
    const auto *txRadio = transmission->getTransmitterRadio();
    Coord txVel = (txRadio && txRadio->getAntenna() && txRadio->getAntenna()->getMobility())
        ? txRadio->getAntenna()->getMobility()->getCurrentVelocity() : Coord::ZERO;
    if (reflected)
        txVel.z = -txVel.z; // The image moves oppositely in the boundary normal.
    const Coord rxVel = (receiverRadio && receiverRadio->getAntenna() && receiverRadio->getAntenna()->getMobility())
        ? receiverRadio->getAntenna()->getMobility()->getCurrentVelocity() : Coord::ZERO;
    const double radialSpeed = computeRadialSpeed(txPos, txVel, rxPos, rxVel);
    return makeShared<AcousticReceptionPathLoss>(this, propagationSpeed, distance, radialSpeed, reflectionPower);
}

m AcousticPathLoss::computeRange(mps propagationSpeed, Hz frequency, double loss) const
{
    if (std::isnan(frequency.get()) || std::isnan(loss))
        return m(NaN);
    double absorptionPerMeter = computeAbsorptionPerMeter(frequency);
    if (loss < 0 || loss > 1)
        throw cRuntimeError("Acoustic gain must be in [0,1]");
    if (loss == 0)
        return m(std::numeric_limits<double>::infinity());
    if (loss == 1)
        return referenceDistance;

    double targetLoss = -10 * std::log10(loss);
    m lower = referenceDistance;
    m upper = lower;
    const m maxDistance(std::numeric_limits<double>::max());
    // Spreading and absorption both increase with distance. Bracket the root
    // first so bisection does not depend on the scale of the scenario.
    while (computeTransmissionLoss(upper, absorptionPerMeter) < targetLoss) {
        if (upper == maxDistance)
            throw cRuntimeError("Acoustic range exceeds representable distance");
        lower = upper;
        upper = upper < maxDistance / 2 ? upper * 2 : maxDistance;
    }
    for (int iteration = 0; iteration < 32; iteration++) {
        m middle = lower + (upper - lower) / 2;
        if (computeTransmissionLoss(middle, absorptionPerMeter) < targetLoss)
            lower = middle;
        else
            upper = middle;
    }
    return lower + (upper - lower) / 2;
}

} // namespace physicallayer
} // namespace inet
