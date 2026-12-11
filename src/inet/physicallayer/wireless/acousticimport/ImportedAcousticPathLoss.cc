// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticimport/ImportedAcousticPathLoss.h"

#include "inet/common/ModuleAccess.h"
#include "inet/physicallayer/wireless/acousticimport/AcousticChannelData.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet {
namespace physicallayer {

Define_Module(ImportedAcousticPathLoss);

namespace {

class ImportedReceptionPathLoss : public IReceptionPathLoss
{
  protected:
    const AcousticChannelData::Snapshot snapshot;

  public:
    explicit ImportedReceptionPathLoss(const AcousticChannelData::Snapshot& snapshot) : snapshot(snapshot) {}
    virtual double computePathLoss(Hz frequency) const override { return snapshot.interpolateGain(frequency.get()); }
    virtual std::ostream& printToStream(std::ostream& stream, int level, int evFlags) const override
    {
        return stream << "ImportedReceptionPathLoss at " << snapshot.time;
    }
};

} // namespace

void ImportedAcousticPathLoss::initialize(int stage)
{
    PathLossBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL)
        channelData = getModuleFromPar<AcousticChannelData>(par("channelDataModule"), this);
}

Ptr<const IReceptionPathLoss> ImportedAcousticPathLoss::computeReceptionPathLoss(const IRadio *receiverRadio,
        const ITransmission *transmission, const IArrival *arrival) const
{
    const auto& sample = channelData->lookup(transmission, receiverRadio->getAntenna()->getMobility());
    ASSERT(arrival->getStartTime() - transmission->getStartTime() == sample.delay);
    return makeShared<ImportedReceptionPathLoss>(sample);
}

} // namespace physicallayer
} // namespace inet
