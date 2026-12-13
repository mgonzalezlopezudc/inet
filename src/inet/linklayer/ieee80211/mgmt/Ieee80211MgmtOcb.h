//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IEEE80211MGMT_OCB_H
#define __INET_IEEE80211MGMT_OCB_H

#include "inet/linklayer/ieee80211/mgmt/Ieee80211MgmtAdhoc.h"

namespace inet::ieee80211 {

/**
 * IEEE 802.11 management module for Outside the Context of a BSS (OCB) operation.
 *
 * Configures the station MIB mode to OCB during initialization so frames can be
 * exchanged without association or BSS synchronization per IEEE Std 802.11 clause 11.18.
 */
class INET_API Ieee80211MgmtOcb : public Ieee80211MgmtAdhoc
{
  protected:
    /**
     * Sets the MIB mode to Ieee80211Mib::OCB in the local initialization stage.
     *
     * @param stage Current initialization stage.
     */
    virtual void initialize(int stage) override;
};

} // namespace inet::ieee80211

#endif
