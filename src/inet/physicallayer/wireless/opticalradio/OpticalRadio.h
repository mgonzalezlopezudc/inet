// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_OPTICALRADIO_H
#define __INET_OPTICALRADIO_H

#include "inet/physicallayer/wireless/generic/GenericRadio.h"

namespace inet::physicallayer {

class INET_API OpticalRadio : public GenericRadio
{
  protected:
    virtual void initialize(int stage) override;
    virtual void endReception(cMessage *timer) override;

  public:
    virtual void setRadioMode(RadioMode newRadioMode) override;
};

} // namespace inet::physicallayer

#endif
