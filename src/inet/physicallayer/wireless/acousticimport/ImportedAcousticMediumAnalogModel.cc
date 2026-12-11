// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <array>
#include <iterator>

#include "inet/common/math/Functions.h"
#include "inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalMediumAnalogModel.h"

namespace inet {
namespace physicallayer {

namespace {

using SpectralDomain = Domain<simsec, Hz>;
using AttenuationFunction = IFunction<double, SpectralDomain>;

class BoundedAttenuationFunction : public FunctionBase<double, SpectralDomain>
{
    static constexpr int NUM_CELLS = 10;

    struct Cell {
        Hz lower;
        double gain;
    };

    std::array<Cell, NUM_CELLS + 2> cells;

  public:
    BoundedAttenuationFunction(Hz lower, Hz upper, const AttenuationFunction& attenuation)
    {
        double leftGain = attenuation.getValue(Point<simsec, Hz>(simsec(0), lower));
        cells.front() = {getLowerBound<Hz>(), leftGain};
        Hz left = lower;
        for (int i = 1; i <= NUM_CELLS; ++i) {
            Hz right = i == NUM_CELLS ? upper : lower + (upper - lower) * i / NUM_CELLS;
            if (right <= left)
                throw cRuntimeError("The imported acoustic band is too narrow to sample");
            double rightGain = attenuation.getValue(Point<simsec, Hz>(simsec(0), right));
            cells[i] = {left, (leftGain + rightGain) / 2};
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

class ImportedAcousticMediumAnalogModel : public DimensionalMediumAnalogModel
{
  protected:
    Ptr<const AttenuationFunction> approximateAttenuation(Hz centerFrequency, Hz bandwidth,
            const Ptr<const AttenuationFunction>& attenuation) const override
    {
        return makeShared<BoundedAttenuationFunction>(centerFrequency - bandwidth / 2, centerFrequency + bandwidth / 2, *attenuation);
    }
};

Define_Module(ImportedAcousticMediumAnalogModel);

} // namespace physicallayer
} // namespace inet
