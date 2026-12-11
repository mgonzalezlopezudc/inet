// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IMPORTEDACOUSTICPATHLOSS_H
#define __INET_IMPORTEDACOUSTICPATHLOSS_H

#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace inet {
namespace physicallayer {

class AcousticChannelData;

class INET_API ImportedAcousticPathLoss : public PathLossBase
{
  protected:
    const AcousticChannelData *channelData = nullptr;

    virtual void initialize(int stage) override;

  public:
    virtual Ptr<const IReceptionPathLoss> computeReceptionPathLoss(const IRadio *receiverRadio,
        const ITransmission *transmission, const IArrival *arrival) const override;
    virtual double computeDistancePathLoss(mps propagationSpeed, Hz frequency, m distance) const override { return NaN; }
    virtual m computeRange(mps propagationSpeed, Hz frequency, double loss) const override { return m(NaN); }
};

} // namespace physicallayer
} // namespace inet

#endif
