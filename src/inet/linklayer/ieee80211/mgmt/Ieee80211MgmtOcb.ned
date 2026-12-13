//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.mgmt;

//
// IEEE 802.11 management module for operation outside the context of a BSS (OCB).
//
// Extends ~Ieee80211MgmtAdhoc by configuring the station MIB to OCB mode during
// initialization per IEEE Std 802.11 clause 11.18, allowing immediate data frame
// exchange without scanning, authentication, association, or BSS synchronization.
// Optional OCB management frames and services are not modeled.
//
// @see ~Ieee80211MgmtAdhoc, ~ItsG5Interface
//
simple Ieee80211MgmtOcb extends Ieee80211MgmtAdhoc
{
    parameters:
        @class(Ieee80211MgmtOcb);
}
