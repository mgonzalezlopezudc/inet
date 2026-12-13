//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.linklayer.ieee80211.llc.Ieee80211LlcLpd;

//
// Profile-2 ITS-G5 Logical Link Control module supporting NGV EPD and legacy LPD.
//
// Inspects the outgoing packet's ~ItsG5TransmissionReq tag (adding one if absent)
// to select between IEEE 802 EtherType Protocol Discrimination (EPD, ~Ieee802EpdHeader)
// for `ITS_G5_NGV` frames and IEEE 802.2 LLC/SNAP LPD for `ITS_G5_NON_NGV_10`
// legacy frames. Normalizes repetition counts to 0 unless the frame uses
// `ITS_G5_NON_NGV_10` with a multicast destination, and decapsulates incoming
// packets according to the received PHY mode (~Ieee80211ModeInd).
//
// @see ~ItsG5TransmissionReq, ~ItsG5Interface, ~ItsG5RateSelection, ~Ieee80211LlcLpd
//
simple ItsG5Llc extends Ieee80211LlcLpd
{
    parameters:
        int legacyEtherType = default(-1); // EtherType whose packets default to `ITS_G5_NON_NGV_10` when no ~ItsG5TransmissionReq tag is present (-1 disables).
        @class(ItsG5Llc);
}
