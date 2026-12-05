//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.linklayer.ieee80211.mac.rateselection.QosRateSelection;

simple ItsG5RateSelection extends QosRateSelection
{
    double legacyDataBitrate @unit(bps) = default(6Mbps);
    @class(ItsG5RateSelection);
}
