// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICPERRADIO_H
#define __INET_ACOUSTICPERRADIO_H

#include "inet/physicallayer/wireless/generic/GenericRadio.h"

namespace inet::physicallayer {

class INET_API AcousticPerRadio : public GenericRadio
{
  protected:
    virtual void initialize(int stage) override;
    virtual void endReception(cMessage *timer) override;
    // Checks the transmit and receive components for this radio's frame format.
    virtual bool hasCompatiblePerComponents() const;
};

} // namespace inet::physicallayer

#endif
