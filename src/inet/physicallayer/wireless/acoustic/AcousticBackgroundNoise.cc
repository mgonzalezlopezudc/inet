// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acoustic/AcousticBackgroundNoise.h"

#include "inet/common/math/Functions.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalNoise.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/BandListening.h"

namespace inet::physicallayer {

using namespace math;

Define_Module(AcousticBackgroundNoise);

static constexpr int MIN_FREQUENCY_HZ = 1000;
static constexpr int MAX_FREQUENCY_HZ = 50000;
static constexpr int BIN_WIDTH_HZ = 10;
static constexpr double REFERENCE_POWER = 1e-12 / (1025 * 1500);

// Stojanovic (WUWNet 2006), equation (6). The components add in linear power.
static WpHz computePowerDensity(double frequencyKHz, double shipping, double windSpeed)
{
    const double logFrequency = std::log10(frequencyKHz);
    const double turbulence = 17 - 30 * logFrequency;
    const double shippingLevel = 40 + 20 * (shipping - 0.5) + 26 * logFrequency
        - 60 * std::log10(frequencyKHz + 0.03);
    const double waves = 50 + 7.5 * std::sqrt(windSpeed) + 20 * logFrequency
        - 40 * std::log10(frequencyKHz + 0.4);
    const double thermal = -15 + 20 * logFrequency;
    return WpHz(REFERENCE_POWER * (std::pow(10, turbulence / 10) + std::pow(10, shippingLevel / 10)
        + std::pow(10, waves / 10) + std::pow(10, thermal / 10)));
}

void AcousticBackgroundNoise::initialize(int stage)
{
    Module::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        double shipping = par("shippingActivity");
        double windSpeed = par("windSpeed");
        if (!std::isfinite(shipping) || shipping < 0 || shipping > 1)
            throw cRuntimeError("Acoustic shipping activity must be in [0, 1]");
        if (!std::isfinite(windSpeed) || windSpeed < 0 || windSpeed > 15)
            throw cRuntimeError("Acoustic wind speed must be in [0, 15] m/s");
        std::map<Hz, double> bins;
        bins.emplace(getLowerBound<Hz>(), 0);
        for (int lower = MIN_FREQUENCY_HZ; lower < MAX_FREQUENCY_HZ; lower += BIN_WIDTH_HZ)
            bins.emplace(Hz(lower), computePowerDensity((lower + BIN_WIDTH_HZ / 2.0) / 1000, shipping, windSpeed).get());
        bins.emplace(Hz(MAX_FREQUENCY_HZ), 0);
        bins.emplace(getUpperBound<Hz>(), 0);
        const auto frequencyDensity = makeShared<Interpolated1DFunction<double, Hz>>(bins, &LeftInterpolator<Hz, double>::singleton);
        const auto densityUnit = makeShared<ConstantFunction<WpHz, Domain<simsec>>>(WpHz(1));
        powerDensity = makeShared<Combined2DFunction<WpHz, simsec, Hz>>(densityUnit, frequencyDensity);
    }
}

const INoise *AcousticBackgroundNoise::computeNoise(const IListening *listening) const
{
    const auto band = check_and_cast<const BandListening *>(listening);
    const auto center = band->getCenterFrequency();
    const auto bandwidth = band->getBandwidth();
    const auto lower = center - bandwidth / 2;
    const auto upper = center + bandwidth / 2;
    if (!std::isfinite(lower.get()) || !std::isfinite(upper.get()) || lower >= upper)
        throw cRuntimeError("Acoustic noise requires a finite band with positive width");
    // The medium visualizer requests an auxiliary spectrum without a receiver radio.
    if (band->getReceiverRadio() != nullptr && (lower < Hz(MIN_FREQUENCY_HZ) || upper > Hz(MAX_FREQUENCY_HZ)))
        throw cRuntimeError("Acoustic listening band must lie within 1000 to 50000 Hz");
    auto start = band->getStartTime();
    auto end = band->getEndTime();
    const auto window = makeShared<Boxcar2DFunction<double, simsec, Hz>>(simsec(start), simsec(end), lower, upper, 1);
    return new DimensionalNoise(start, end, center, bandwidth, powerDensity->multiply(window));
}

} // namespace inet::physicallayer
