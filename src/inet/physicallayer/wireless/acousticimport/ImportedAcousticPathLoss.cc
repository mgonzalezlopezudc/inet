// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticimport/ImportedAcousticPathLoss.h"

#include "inet/common/ModuleAccess.h"
#include "inet/physicallayer/wireless/acousticimport/ImportedAcousticArrival.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IRadio.h"

namespace inet {
namespace physicallayer {

Define_Module(ImportedAcousticPathLoss);

std::ostream& ImportedAcousticPathLoss::ReceptionPathLoss::printToStream(std::ostream& stream, int level, int evFlags) const
{
    return stream << "ImportedReceptionPathLoss at " << snapshot.time;
}

void ImportedAcousticPathLoss::initialize(int stage)
{
    PathLossBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL)
        channelData = getModuleFromPar<AcousticChannelData>(par("channelDataModule"), this);
}

Ptr<const IReceptionPathLoss> ImportedAcousticPathLoss::computeReceptionPathLoss(const IRadio *receiverRadio,
        const ITransmission *transmission, const IArrival *arrival) const
{
    const auto *importedArrival = dynamic_cast<const ImportedAcousticArrival *>(arrival);
    if (importedArrival && importedArrival->getChannelData() == channelData)
        return makeShared<ReceptionPathLoss>(importedArrival->getSnapshot());
    if (channelData->par("interpolateSnapshots").boolValue())
        throw cRuntimeError("Interpolated acoustic attenuation requires an arrival from the same channel dataset");
    const auto& sample = channelData->lookup(transmission, receiverRadio->getAntenna()->getMobility());
    ASSERT(arrival->getStartTime() - transmission->getStartTime() == sample.delay);
    return makeShared<ReceptionPathLoss>(sample);
}

} // namespace physicallayer
} // namespace inet
