// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IMPORTEDACOUSTICPATHLOSS_H
#define __INET_IMPORTEDACOUSTICPATHLOSS_H

#include "inet/physicallayer/wireless/acousticimport/AcousticChannelData.h"
#include "inet/physicallayer/wireless/common/base/packetlevel/PathLossBase.h"

namespace inet {
namespace physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Reads effective attenuation for the path selected at departure. The imported channel already
 * accounts for the modeled propagation losses.
 */
class INET_API ImportedAcousticPathLoss : public PathLossBase
{
  public:
    /** Evaluates frequency-dependent gain from the snapshot selected for this arrival. */
    class INET_API ReceptionPathLoss : public IReceptionPathLoss
    {
        const AcousticChannelData::Snapshot snapshot;

      public:
        explicit ReceptionPathLoss(const AcousticChannelData::Snapshot& snapshot) : snapshot(snapshot) {}
        const std::vector<AcousticChannelData::FrequencySample>& getSamples() const { return snapshot.samples; }
        double computePathLoss(Hz frequency) const override { return snapshot.interpolateGain(frequency.get()); }
        std::ostream& printToStream(std::ostream& stream, int level, int evFlags) const override;
    };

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
