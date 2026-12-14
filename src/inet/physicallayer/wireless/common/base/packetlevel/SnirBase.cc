//
// Copyright (C) 2013 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//


#include "inet/physicallayer/wireless/common/base/packetlevel/SnirBase.h"

#include "inet/physicallayer/wireless/common/contract/packetlevel/IErrorModel.h"

namespace inet {

namespace physicallayer {

SnirBase::SnirBase(const IReception *reception, const INoise *noise) :
    reception(reception),
    noise(noise)
{
}

double SnirBase::getWholePacketErrorRate(const IErrorModel *errorModel) const
{
    auto model = packetErrorRateModel.load();
    if (model == errorModel) {
        double rate = packetErrorRate.load();
        if (!std::isnan(rate))
            return rate;
    }
    // Only the first model publishes a rate. Concurrent readers can compute their own without waiting.
    double rate = errorModel->computePacketErrorRate(this, IRadioSignal::SIGNAL_PART_WHOLE);
    if (model == nullptr && packetErrorRateModel.compare_exchange_strong(model, errorModel))
        packetErrorRate.store(rate);
    return rate;
}

std::ostream& SnirBase::printToStream(std::ostream& stream, int level, int evFlags) const
{
    if (level <= PRINT_LEVEL_TRACE)
        stream << EV_FIELD(reception, printFieldToString(reception, level + 1, evFlags))
               << EV_FIELD(noise, printFieldToString(noise, level + 1, evFlags));
    return stream;
}

} // namespace physicallayer

} // namespace inet

