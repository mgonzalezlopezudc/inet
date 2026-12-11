//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSG5INTERFACE_H
#define __INET_ITSG5INTERFACE_H

#include "inet/networklayer/common/NetworkInterface.h"

namespace inet::ieee80211 {

class INET_API ItsG5Interface : public NetworkInterface
{
  protected:
    virtual void initialize(int stage) override;
};

} // namespace inet::ieee80211

#endif
