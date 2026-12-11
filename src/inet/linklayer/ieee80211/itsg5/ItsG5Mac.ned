//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.linklayer.ieee80211.mac.Ieee80211Mac;

module ItsG5Mac extends Ieee80211Mac
{
    parameters:
        @class(ItsG5Mac);
        tx.typename = "ItsG5Tx";
}
