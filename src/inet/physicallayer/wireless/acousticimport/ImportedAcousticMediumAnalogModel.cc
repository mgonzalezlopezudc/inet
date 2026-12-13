// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <iterator>

#include "inet/common/math/Functions.h"
#include "inet/physicallayer/wireless/acousticimport/ImportedAcousticPathLoss.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalMediumAnalogModel.h"

namespace inet {
namespace physicallayer {

namespace {

using SpectralDomain = Domain<simsec, Hz>;
using AttenuationFunction = IFunction<double, SpectralDomain>;

/**
 * @ingroup maritime_acoustic
 *
 * Evaluates the imported attenuation over its supported spectral domain.
 */
class BoundedAttenuationFunction : public FunctionBase<double, SpectralDomain>
{
    static constexpr int NUM_CELLS = 10;

    struct Cell {
        Hz lower;
        double gain;
    };

    std::array<Cell, NUM_CELLS + 2> cells;

  public:
    BoundedAttenuationFunction(Hz lower, Hz upper, const std::vector<AcousticChannelData::FrequencySample>& samples,
            const AttenuationFunction& attenuation)
    {
        auto getGain = [&](Hz frequency) { return attenuation.getValue(Point<simsec, Hz>(simsec(0), frequency)); };
        auto knot = std::upper_bound(samples.begin(), samples.end(), lower.get(),
                [](double frequency, const AcousticChannelData::FrequencySample& sample) { return frequency < sample.frequencyHz; });
        double leftGain = getGain(lower);
        cells.front() = {getLowerBound<Hz>(), leftGain};
        Hz left = lower;
        for (int i = 1; i <= NUM_CELLS; ++i) {
            Hz right = i == NUM_CELLS ? upper : lower + (upper - lower) * i / NUM_CELLS;
            if (right <= left)
                throw cRuntimeError("The imported acoustic band is too narrow to sample");
            double rightGain = getGain(right);
            // Integrate each linear segment of the imported gain within this cell.
            double integral = 0;
            Hz segmentStart = left;
            double startGain = leftGain;
            for (; knot != samples.end() && Hz(knot->frequencyHz) < right; ++knot) {
                Hz segmentEnd(knot->frequencyHz);
                double endGain = getGain(segmentEnd);
                integral += (segmentEnd - segmentStart).get() * (startGain + endGain) / 2;
                segmentStart = segmentEnd;
                startGain = endGain;
            }
            integral += (right - segmentStart).get() * (startGain + rightGain) / 2;
            cells[i] = {left, integral / (right - left).get()};
            if (knot != samples.end() && Hz(knot->frequencyHz) == right)
                ++knot;
            left = right;
            leftGain = rightGain;
        }
        // Extend the edge values for partitions outside the transmitted spectrum.
        // The channel lookup itself samples only the validated nominal band.
        cells.back() = {upper, leftGain};
    }

    double getValue(const SpectralDomain::P& point) const override
    {
        Hz frequency = std::get<1>(point);
        auto next = std::upper_bound(cells.begin(), cells.end(), frequency,
                [](Hz value, const Cell& cell) { return value < cell.lower; });
        return std::prev(next)->gain;
    }

    void partition(const SpectralDomain::I& interval,
            std::function<void(const SpectralDomain::I&, const AttenuationFunction *)> callback) const override
    {
        if (interval.isEmpty())
            return;
        if (interval.getFixed() & 0b01) {
            ConstantFunction<double, SpectralDomain> value(getValue(interval.getLower()));
            callback(interval, &value);
        }
        else {
            for (size_t i = 0; i < cells.size(); ++i) {
                Hz upper = i + 1 == cells.size() ? getUpperBound<Hz>() : cells[i + 1].lower;
                auto cell = interval.getReplaced<Hz, 1>(Interval<Hz>(Point<Hz>(cells[i].lower), Point<Hz>(upper), 0b1, 0b0, 0b0));
                auto intersection = interval.getIntersected(cell);
                if (!intersection.isEmpty()) {
                    ConstantFunction<double, SpectralDomain> value(cells[i].gain);
                    callback(intersection, &value);
                }
            }
        }
    }
};

} // namespace

/**
 * @ingroup maritime_acoustic
 *
 * Applies imported path attenuation to the dimensional signal over its frequency band.
 */
class ImportedAcousticMediumAnalogModel : public DimensionalMediumAnalogModel
{
  protected:
    Ptr<const AttenuationFunction> approximateAttenuation(Hz centerFrequency, Hz bandwidth, const IReceptionPathLoss& pathLoss,
            const Ptr<const AttenuationFunction>& attenuation) const override
    {
        auto imported = dynamic_cast<const ImportedAcousticPathLoss::ReceptionPathLoss *>(&pathLoss);
        if (imported == nullptr)
            throw cRuntimeError("Frequency-resolved imported attenuation requires ImportedAcousticPathLoss");
        return makeShared<BoundedAttenuationFunction>(centerFrequency - bandwidth / 2, centerFrequency + bandwidth / 2,
                imported->getSamples(), *attenuation);
    }
};

Define_Module(ImportedAcousticMediumAnalogModel);

} // namespace physicallayer
} // namespace inet
