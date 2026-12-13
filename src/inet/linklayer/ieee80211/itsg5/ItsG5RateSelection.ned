//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.linklayer.ieee80211.mac.rateselection.QosRateSelection;

//
// Rate selection module for ITS-G5 profile 2 supporting legacy 10 MHz and NGV modes.
//
// Extends ~QosRateSelection by inspecting ~ItsG5TransmissionReq tags on outgoing
// data frames (and RTS frames protecting them). Selects the configured legacy
// IEEE 802.11p 10 MHz mode for `ITS_G5_NON_NGV_10` requests, or selects an IEEE
// 802.11bd NGV mode matching the base MCS and the requested `midamblePeriodicity`.
//
// @see ~ItsG5TransmissionReq, ~ItsG5Interface, ~ItsG5Mac, ~QosRateSelection
//
simple ItsG5RateSelection extends QosRateSelection
{
    double legacyDataBitrate @unit(bps) = default(6Mbps); // IEEE 802.11p 10 MHz OFDM bitrate used for `ITS_G5_NON_NGV_10` transmissions.
    @class(ItsG5RateSelection);
}
