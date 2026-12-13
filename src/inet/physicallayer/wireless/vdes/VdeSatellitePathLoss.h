// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESATELLITEPATHLOSS_H
#define __INET_VDESATELLITEPATHLOSS_H

#include "inet/physicallayer/wireless/common/pathloss/FreeSpacePathLoss.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_sat
 *
 * Tests satellite visibility before evaluating the propagation loss of a visible path.
 */
class INET_API VdeSatellitePathLoss : public FreeSpacePathLoss
{
  public:
    static constexpr double MAXIMUM_SLANT_RANGE = 3000000;

    /**
     * Require a path within the maximum slant range that does not pass through the WGS84
     * ellipsoid.
     */
    static bool isVisible(const Coord& source, const Coord& destination);
    virtual Ptr<const IReceptionPathLoss> computeReceptionPathLoss(const IRadio *receiver,
        const ITransmission *transmission, const IArrival *arrival) const override;
};

} // namespace inet::physicallayer

#endif
