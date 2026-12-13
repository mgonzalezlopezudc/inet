// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_OPTICALRADIOMEDIUM_H
#define __INET_OPTICALRADIOMEDIUM_H

#include "inet/physicallayer/wireless/common/medium/RadioMedium.h"

namespace inet::physicallayer {

class OpticalRadio;

/**
 * @ingroup maritime_underwater
 *
 * Manages optical reception decisions and completion for the optical radios registered on the
 * medium.
 */
class INET_API OpticalRadioMedium : public RadioMedium
{
    friend class OpticalRadio;

  public:
    virtual void addRadio(const IRadio *radio) override;
    virtual const IReceptionDecision *getReceptionDecision(const IRadio *radio, const IListening *listening,
            const ITransmission *transmission, IRadioSignal::SignalPart part) const override;

  protected:
    virtual const IReceptionResult *computeReceptionResult(const IRadio *radio, const IListening *listening,
            const ITransmission *transmission) const override;

  private:
    bool completeReception(const IRadio *radio, const IWirelessSignal *signal);
};

} // namespace inet::physicallayer

#endif
