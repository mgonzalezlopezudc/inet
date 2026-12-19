// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICBACKGROUNDNOISE_H
#define __INET_ACOUSTICBACKGROUNDNOISE_H

#include "inet/common/Module.h"
#include "inet/common/geometry/common/Coord.h"
#include "inet/common/math/IFunction.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IBackgroundNoise.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Supplies the background spectrum for the analytical acoustic channel. Source levels
 * and thresholds must use the same power reference.
 */
class INET_API AcousticBackgroundNoise : public Module, public IBackgroundNoise
{
  protected:
    struct NoiseSource {
        Coord position;
        double halfPowerRadius;
        double excess;
    };
    std::vector<NoiseSource> sources;
    Ptr<const math::IFunction<WpHz, math::Domain<simsec, Hz>>> powerDensity;

    virtual void initialize(int stage) override;

  public:
    virtual const INoise *computeNoise(const IListening *listening) const override;
};

} // namespace inet::physicallayer

#endif
