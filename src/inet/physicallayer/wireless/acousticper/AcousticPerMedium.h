// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERMEDIUM_H
#define __INET_ACOUSTICPERMEDIUM_H

#include <set>
#include "inet/physicallayer/wireless/common/medium/RadioMedium.h"

namespace inet::physicallayer {

class AcousticPerRadio;

/**
 * @ingroup maritime_acoustic
 *
 * Coordinates whole-signal decisions for paired acoustic packet error radios. The medium controls
 * when a receiver may commit a decision.
 */
class INET_API AcousticPerMedium : public RadioMedium
{
    friend class AcousticPerRadio;

  private:
    const IRadio *authorizedRadio = nullptr;
    const ITransmission *authorizedTransmission = nullptr;
    std::set<const IRadio *> registeredRadios;

  protected:
    virtual const IReceptionDecision *computeReceptionDecision(const IRadio *radio, const IListening *listening, const ITransmission *transmission, IRadioSignal::SignalPart part) const override;

  public:
    /**
     * Check whether this exact radio and transmission pair may commit a whole-signal reception
     * decision.
     */
    bool isAuthorized(const IRadio *radio, const ITransmission *transmission) const;
    virtual void addRadio(const IRadio *radio) override;
    virtual void removeRadio(const IRadio *radio) override;
    virtual const IReceptionDecision *getReceptionDecision(const IRadio *radio, const IListening *listening, const ITransmission *transmission, IRadioSignal::SignalPart part) const override;
    virtual const IReceptionResult *getReceptionResult(const IRadio *radio, const IListening *listening, const ITransmission *transmission) const override;
};

} // namespace inet::physicallayer

#endif
