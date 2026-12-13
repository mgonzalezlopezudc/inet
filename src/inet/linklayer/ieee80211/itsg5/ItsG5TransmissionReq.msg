//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;

namespace inet::ieee80211;

//
// Identifies the ITS-G5 PPDU transmission format selected for profile 2 frames.
//
// @see ~ItsG5TransmissionReq, ~ItsG5Llc, ~ItsG5RateSelection
//
enum ItsG5PpduFormat
{
    ITS_G5_NGV = 0; // IEEE 802.11bd Next Generation V2X (NGV) PPDU format using EPD encapsulation.
    ITS_G5_NON_NGV_10 = 1; // Legacy IEEE 802.11p 10 MHz non-NGV PPDU format using LLC/SNAP LPD encapsulation.
}

//
// Request tag selecting ITS-G5 profile 2 PPDU format, repetitions, and NGV midamble periodicity.
//
// Attached by upper layers or created by ~ItsG5Llc before encapsulation per
// ETSI EN 303 797 V2.1.1 Table 6. ~ItsG5Llc normalizes `repetitions` to 0 unless
// `format` is `ITS_G5_NON_NGV_10` and the destination MAC address is multicast.
//
// @see ~ItsG5Llc, ~ItsG5RateSelection, ~ItsG5Tx, ~ItsG5PpduFormat
//
class ItsG5TransmissionReq extends TagBase
{
    ItsG5PpduFormat format = ITS_G5_NGV; // Target PPDU format (`ITS_G5_NGV` or `ITS_G5_NON_NGV_10`).
    int repetitions = 0; // Number of additional SIFS-spaced repetitions (0..3) for multicast non-NGV frames.
    int midamblePeriodicity = 8; // NGV midamble periodicity in OFDM symbols (valid values: 4, 8, or 16).
}

//
// Local transmit-accounting tag recording the repetition copy index of a transmitted frame.
//
// Attached by ~ItsG5Tx during SIFS-spaced frame repetitions so ~ItsG5Dcc can
// accumulate the total data airtime across all copies of the same exchange.
// The initial transmission has index 0 (or no tag).
//
// @see ~ItsG5Tx, ~ItsG5Dcc, ~ItsG5TransmissionReq
//
class ItsG5RepetitionTag extends TagBase
{
    int copyIndex = 0; // Zero-based transmission copy index (0 for the original PPDU, 1..3 for repetitions).
}
