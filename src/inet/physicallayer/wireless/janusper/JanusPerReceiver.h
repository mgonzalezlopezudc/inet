// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSPERRECEIVER_H
#define __INET_JANUSPERRECEIVER_H

#include "inet/physicallayer/wireless/acousticper/AcousticPerReceiver.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_janus
 *
 * Applies the acoustic packet error model to transmissions matching the baseline JANUS profile.
 */
class INET_API JanusPerReceiver : public AcousticPerReceiver
{
  protected:
    virtual void initialize(int stage) override;

  public:
    virtual bool computeIsReceptionPossible(const IListening *listening, const IReception *reception, IRadioSignal::SignalPart part) const override;
};

} // namespace inet::physicallayer

#endif
