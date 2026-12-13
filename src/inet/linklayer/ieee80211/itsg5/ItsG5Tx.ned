//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.linklayer.ieee80211.mac.Tx;

//
// ITS-G5 profile-2 frame transmitter with non-NGV duration signaling and repetitions.
//
// Extends ~Tx to implement IEEE Std 802.11-2024 clauses 31.2 and 32.2.5.2. Adjusts
// MAC Duration/ID fields for non-NGV interoperability and performs back-to-back
// SIFS-spaced retransmissions of group-addressed `ITS_G5_NON_NGV_10` frames as
// requested by ~ItsG5TransmissionReq, tagging each copy with ~ItsG5RepetitionTag.
//
// @see ~ItsG5Mac, ~ItsG5TransmissionReq, ~ItsG5RepetitionTag, ~Tx
//
simple ItsG5Tx extends Tx
{
    @class(ItsG5Tx);
}
