//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IEEE80211MGMT_OCB_H
#define __INET_IEEE80211MGMT_OCB_H

#include "inet/linklayer/ieee80211/mgmt/Ieee80211MgmtAdhoc.h"

namespace inet::ieee80211 {

class INET_API Ieee80211MgmtOcb : public Ieee80211MgmtAdhoc
{
  protected:
    virtual void initialize(int stage) override;
};

} // namespace inet::ieee80211

#endif
