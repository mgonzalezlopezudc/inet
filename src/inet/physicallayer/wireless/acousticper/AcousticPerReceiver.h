// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERRECEIVER_H
#define __INET_ACOUSTICPERRECEIVER_H

#include <memory>
#include "inet/physicallayer/wireless/acousticper/AcousticPerProfile.h"
#include "inet/physicallayer/wireless/acousticper/AcousticPerTable.h"
#include "inet/physicallayer/wireless/common/radio/packetlevel/ReceptionDecision.h"
#include "inet/physicallayer/wireless/generic/GenericReceiver.h"

namespace inet::physicallayer {

class AcousticPerMedium;

/**
 * @ingroup maritime_acoustic
 *
 * Looks up packet error probability from the reception's signal quality and commits a whole-signal
 * decision through AcousticPerMedium.
 */
class INET_API AcousticPerReceiver : public GenericReceiver
{
    friend class AcousticPerMedium;

  private:
    std::unique_ptr<AcousticPerTable> table;
    std::unique_ptr<AcousticPerProfile> profile;
    mutable long outOfRangeCount = 0;
    mutable long attemptCount = 0;
    mutable long failureCount = 0;
    const IReceptionDecision *commitDecision(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part, const IInterference *interference, const ISnir *snir) const;

  protected:
    virtual void initialize(int stage) override;
    virtual void finish() override;
    const AcousticPerProfile& getProfile() const { return *profile; }

  public:
    virtual bool computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const override;
    virtual bool computeIsReceptionSuccessful(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part, const IInterference *interference, const ISnir *snir) const override;
    virtual const IReceptionDecision *computeReceptionDecision(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part, const IInterference *interference, const ISnir *snir) const override;
    virtual const IReceptionResult *computeReceptionResult(const IListening *listening, const IReception *reception, const IInterference *interference, const ISnir *snir, const std::vector<const IReceptionDecision *> *decisions) const override;
};

} // namespace inet::physicallayer

#endif
