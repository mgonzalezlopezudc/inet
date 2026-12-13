// SPDX-License-Identifier: LGPL-3.0-or-later

#include <cmath>

#include "inet/physicallayer/wireless/common/propagation/ConstantSpeedPropagation.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_underwater
 *
 * Models constant-speed optical propagation through water with positive refractive index and speed.
 */
class OpticalPropagation : public ConstantSpeedPropagation
{
  protected:
    virtual void initialize(int stage) override
    {
        if (stage == INITSTAGE_LOCAL) {
            const double index = par("refractiveIndex");
            const double speed = par("propagationSpeed");
            if (!std::isfinite(index) || index <= 0 || !std::isfinite(speed) || speed <= 0)
                throw cRuntimeError("Optical refractive index and propagation speed must be finite and positive");
        }
        ConstantSpeedPropagation::initialize(stage);
    }
};

Define_Module(OpticalPropagation);

} // namespace inet::physicallayer
