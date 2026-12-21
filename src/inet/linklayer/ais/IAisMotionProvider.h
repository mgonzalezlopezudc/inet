// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IAISMOTIONPROVIDER_H
#define __INET_IAISMOTIONPROVIDER_H

#include "inet/common/INETDefs.h"
#include "inet/common/INETMath.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Station coordinates in 1/600000 degree, speed in knots and course and heading
 * in degrees. Each component defaults to its unavailable value.
 */
struct AisStationMotion {
    int longitude = 108600000;
    int latitude = 54600000;
    double speedKnots = NaN;
    double course = NaN;
    double heading = NaN;
};

/**
 * @ingroup maritime_ais
 *
 * Supplies the local station's current motion for AIS and VDES decisions.
 */
class INET_API IAisMotionProvider
{
  public:
    virtual ~IAisMotionProvider() = default;
    virtual AisStationMotion getMotion() const = 0;
};

} // namespace inet::ais

#endif
