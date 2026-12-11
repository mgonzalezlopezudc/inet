//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.linklayer.ieee80211.llc.Ieee80211LlcLpd;

// Profile 2 uses EPD for NGV and LLC/SNAP for NON_NGV_10.
simple ItsG5Llc extends Ieee80211LlcLpd
{
    parameters:
        int legacyEtherType = default(-1); // Default to NON_NGV_10 for this EtherType.
        @class(ItsG5Llc);
}
