// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_OPTICALRECEIVER_H
#define __INET_OPTICALRECEIVER_H

#include "inet/physicallayer/wireless/generic/GenericReceiver.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_underwater
 *
 * Tests band compatibility and received optical power when deciding whether a transmission can be
 * decoded.
 */
class INET_API OpticalReceiver : public GenericReceiver
{
  public:
    static W getReceivedPower(const IReception *reception);
    bool matchesBand(const IListening *listening, const IReception *reception) const;
    bool canDecode(W receivedPower) const;

    virtual bool computeIsReceptionPossible(const IListening *listening, const IReception *reception,
            IRadioSignal::SignalPart part) const override;
    virtual bool computeIsReceptionAttempted(const IListening *listening, const IReception *reception,
            IRadioSignal::SignalPart part, const IInterference *interference) const override;
    virtual const IListeningDecision *computeListeningDecision(const IListening *listening,
            const IInterference *interference) const override;

  protected:
    virtual void initialize(int stage) override;

  private:
    W sensitivity = W(NaN);
};

} // namespace inet::physicallayer

#endif
