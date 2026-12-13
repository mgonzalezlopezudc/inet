//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.linklayer.ieee80211.mac.Ieee80211Mac;

//
// Profile-2 ITS-G5 MAC layer with duplicate-repetition suppression.
//
// Extends ~Ieee80211Mac for IEEE 802.11bd / ITS-G5 profile 2 operation and uses
// ~ItsG5Tx as its frame transmitter. Tracks received SIFS-spaced repetitions of
// group-addressed `ITS_G5_NON_NGV_10` frames (keyed by transmitter, receiver,
// sequence number, fragment number, and TID) and suppresses redundant copies before
// passing frames to the upper layer.
//
// @see ~ItsG5Tx, ~ItsG5Interface, ~ItsG5RateSelection, ~Ieee80211Mac
//
module ItsG5Mac extends Ieee80211Mac
{
    parameters:
        @class(ItsG5Mac);
        tx.typename = "ItsG5Tx"; // Uses the ITS-G5 transmitter supporting non-NGV duration signaling and repetitions.
}
