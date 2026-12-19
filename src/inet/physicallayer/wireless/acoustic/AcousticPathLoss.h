// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPATHLOSS_H
#define __INET_ACOUSTICPATHLOSS_H

#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace inet {
namespace physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Combines geometric spreading with frequency-dependent Thorp absorption relative to a reference
 * distance.
 */
class INET_API AcousticPathLoss : public PathLossBase
{
  protected:
    m referenceDistance = m(1);
    double spreadingFactor = 1.5;
    bool enableDopplerPenalty = false;
    double dopplerCoherenceBandwidthHz = 20.0;

    virtual void initialize(int stage) override;
    double computeAbsorptionPerMeter(Hz frequency) const;
    double computeTransmissionLoss(m distance, double absorptionPerMeter) const;

  public:
    static double computeRadialSpeed(const Coord& txPos, const Coord& txVel, const Coord& rxPos, const Coord& rxVel);
    static double computeDopplerShiftHz(double frequencyHz, double radialSpeedMps, double soundSpeedMps);
    double computeDopplerGainFactor(double dopplerShiftHz) const;

    virtual double computeDistancePathLoss(mps propagationSpeed, Hz frequency, m distance) const override;
    virtual Ptr<const IReceptionPathLoss> computeReceptionPathLoss(const IRadio *receiverRadio, const ITransmission *transmission, const IArrival *arrival) const override;
    virtual m computeRange(mps propagationSpeed, Hz frequency, double loss) const override;
};

} // namespace physicallayer
} // namespace inet

#endif
