// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/physicallayer/wireless/acousticmodemtiming/FixedAcousticModemTransmission.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReceiverAnalogModel.h"
#include "inet/physicallayer/wireless/generic/GenericReceiver.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_acoustic
 *
 * Checks eligibility for the fixed modem timing model before applying generic reception decisions.
 */
class FixedAcousticModemReceiver : public GenericReceiver
{
  public:
    bool computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const override;
};

Define_Module(FixedAcousticModemReceiver);

bool FixedAcousticModemReceiver::computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const
{
    return dynamic_cast<const FixedAcousticModemTransmission *>(reception->getTransmission()) &&
           getAnalogModel()->computeIsReceptionPossible(listening, reception, W(NaN));
}

} // namespace inet::physicallayer
