// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acoustic/AcousticBackgroundNoise.h"

#include <cstdlib>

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
        Ptr<const IFunction<WpHz, Domain<simsec>>> densityUnit;
        auto parse = [](const char *field) {
            char *end = nullptr;
            double value = std::strtod(field, &end);
            if (end == field || *end != '\0' || !std::isfinite(value))
                throw cRuntimeError("Invalid acoustic noise value '%s'", field);
            return value;
        };
        const auto locations = cStringTokenizer(par("noiseSources").stringValue()).asVector();
        if (locations.size() % 5)
            throw cRuntimeError("Acoustic noise sources require x y z radius and excess power");
        for (size_t i = 0; i < locations.size(); i += 5) {
            Coord position(parse(locations[i].c_str()), parse(locations[i + 1].c_str()), parse(locations[i + 2].c_str()));
            double radius = parse(locations[i + 3].c_str());
            double excess = parse(locations[i + 4].c_str());
            if (radius <= 0 || excess < 0)
                throw cRuntimeError("Acoustic noise sources require positive radius and nonnegative excess power");
            sources.push_back({position, radius, excess});
        }
        const auto fields = cStringTokenizer(par("scaleSchedule").stringValue()).asVector();
        if (fields.empty())
            densityUnit = makeShared<ConstantFunction<WpHz, Domain<simsec>>>(WpHz(1));
        else {
            if (fields.size() % 2 || fields.size() > 2048)
                throw cRuntimeError("Acoustic noise scale schedule requires at most 1024 time and multiplier pairs");
            std::map<simsec, WpHz> points;
            double previous = -1;
            for (size_t i = 0; i < fields.size(); i += 2) {
                double time = parse(fields[i].c_str());
                double scale = parse(fields[i + 1].c_str());
                if (time < 0 || time <= previous || scale < 0 || (i == 0 && time != 0))
                    throw cRuntimeError("Acoustic noise schedule must start at zero and use increasing nonnegative times and scales");
                if (!points.emplace(simsec(time), WpHz(scale)).second)
                    throw cRuntimeError("Acoustic noise schedule times must remain distinct at the configured simulation time resolution");
                previous = time;
            }
            points.emplace(getLowerBound<simsec>(), points.begin()->second);
            points.emplace(getUpperBound<simsec>(), points.rbegin()->second);
            densityUnit = makeShared<Interpolated1DFunction<WpHz, simsec>>(points, &LeftInterpolator<simsec, WpHz>::singleton);
        }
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
    // Independent sources add in power. The bounded profile stays finite
    // at a source and halves its excess at the configured radius.
    double multiplier = 1;
    if (band->getReceiverRadio() != nullptr) {
        for (const auto& source : sources) {
            double range = band->getStartPosition().distance(source.position) / source.halfPowerRadius;
            multiplier += source.excess / (1 + range * range);
        }
        if (!std::isfinite(multiplier))
            throw cRuntimeError("Invalid acoustic noise multiplier at receiver");
    }
    const auto window = makeShared<Boxcar2DFunction<double, simsec, Hz>>(simsec(start), simsec(end), lower, upper, multiplier);
    return new DimensionalNoise(start, end, center, bandwidth, powerDensity->multiply(window));
}

} // namespace inet::physicallayer
