//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.mgmt;

// Data service outside the context of a BSS (OCB). The station does not join
// or start a BSS. Optional OCB management services are not modeled.
simple Ieee80211MgmtOcb extends Ieee80211MgmtAdhoc
{
    parameters:
        @class(Ieee80211MgmtOcb);
}
