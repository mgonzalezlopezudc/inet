//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/ieee80211/mgmt/Ieee80211MgmtOcb.h"

namespace inet::ieee80211 {

Define_Module(Ieee80211MgmtOcb);

void Ieee80211MgmtOcb::initialize(int stage)
{
    Ieee80211MgmtBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL)
        // IEEE Std 802.11-2020, 11.18: an OCB station does not join or start a BSS.
        mib->mode = Ieee80211Mib::OCB;
}

} // namespace inet::ieee80211
